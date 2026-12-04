#include <sys/types.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include "sud.h"
#include "shared_area.h"
#include "structs.h"
#include "traps.h"
#include "utils.h"

extern char syscall_after[];
extern char p_sysent[];
extern char sysentvec[];

enum {
    SUD_USER_VA_LIMIT       = 0x0000800000000000ull,
    SUD_USER_VA_MIN         = 0x10000ull,
    SUD_EJUSTRETURN         = -2,
    SUD_PS5_R10_SENTINEL    = 0x515ca11ull,
    SUD_PROC_DYNLIB_OFF     = 0x3e8,
    SUD_SLOT_ACTIVE_SYSENT    = 1,
    SUD_SLOT_ACTIVE_ON_REJECT = 2,
    SUD_DR7_EXEC_DR0          = 0x00000401ull,
};

/* Kernel images assign proc+0x3e8 and check this field when deciding whether
 * to accept a syscall outside the usual entry point.  The field moved twice;
 * keep the supported firmware list explicit so unknown layouts fail closed. */
static inline uint64_t sud_dynlib_allow_offset(uint64_t fw)
{
    switch(fw)
    {
    case 0x100: case 0x101: case 0x102: case 0x112: case 0x114:
    case 0x200: case 0x220: case 0x225: case 0x226: case 0x230:
    case 0x250: case 0x270:
    case 0x300: case 0x310: case 0x320: case 0x321:
    case 0x400: case 0x402: case 0x403: case 0x450: case 0x451:
    case 0x500: case 0x502: case 0x510: case 0x550:
    case 0x600: case 0x602: case 0x650:
    case 0x700: case 0x701:
        return 0x124;
    case 0x720: case 0x740: case 0x760: case 0x761:
        return 0x12c;
    case 0x800: case 0x820: case 0x840: case 0x860:
    case 0x900: case 0x905: case 0x920:
    case 0x940: case 0x960:
    case 0x1000: case 0x1001: case 0x1020: case 0x1040: case 0x1060:
    case 0x1100: case 0x1120: case 0x1140: case 0x1160:
    case 0x1200: case 0x1202: case 0x1220: case 0x1240:
    case 0x1260: case 0x1270:
    case 0x1300: case 0x1320: case 0x1340: case 0x1342:
    case 0x1360: case 0x1400: case 0x1410:
    case 0x1420: case 0x1422: case 0x1423:
        return 0x14c;
    default:
        return 0;
    }
}

static inline void sud_lock(void)
{
    while(__atomic_exchange_n(&shared_area.sud_lock, 1, __ATOMIC_ACQUIRE))
        __asm__ volatile("pause");
}

static inline void sud_unlock(void)
{
    __atomic_store_n(&shared_area.sud_lock, 0, __ATOMIC_RELEASE);
}

static inline size_t sud_count_locked(void)
{
    return __atomic_load_n(&shared_area.sud_active_count, __ATOMIC_RELAXED);
}

static inline void sud_lookup_update_begin(void)
{
    __atomic_fetch_add(&shared_area.sud_lookup_seq, 1, __ATOMIC_SEQ_CST);
}

static inline void sud_lookup_update_end(void)
{
    __atomic_fetch_add(&shared_area.sud_lookup_seq, 1, __ATOMIC_SEQ_CST);
}

static inline void sud_publish_count_locked(size_t count)
{
    __atomic_store_n(&shared_area.sud_single_td,
                     count == 1 ? shared_area.sud_slots[0].td : 0,
                     __ATOMIC_RELAXED);
    __atomic_store_n(&shared_area.sud_active_count, count, __ATOMIC_RELAXED);
}

static inline int is_valid_user_addr(uint64_t addr)
{
    return addr >= SUD_USER_VA_MIN && addr < SUD_USER_VA_LIMIT;
}

static inline uint64_t sud_resolve_td(uint64_t fallback_td)
{
    uint64_t cur_td = 0;
    if(!copy_current_thread_from_pcpu_cached(&cur_td) && cur_td)
        return cur_td;
    return fallback_td;
}

static inline uint64_t sud_resolve_proc(uint64_t td)
{
    uint64_t proc = 0;
    if(td && !kpeek64_checked(td + td_proc, &proc))
        return proc;
    return 0;
}

static inline int sud_resolve_pid(uint64_t proc, uint32_t *pid_out)
{
    uint32_t pid = 0;
    if(!proc || copy_u32_from_kernel(&pid, proc + p_pid))
        return 0;
    *pid_out = pid;
    return 1;
}

static inline void sud_clear_slot_locked(size_t i)
{
    size_t last = sud_count_locked() - 1;
    sud_lookup_update_begin();
    if(i != last)
        shared_area.sud_slots[i] = shared_area.sud_slots[last];
    shared_area.sud_slots[last] = (struct kstuff_sud_slot){0};
    sud_publish_count_locked(last);
    sud_lookup_update_end();
}

static int sud_thread_has_dbregs(uint64_t td, int* has_dbregs)
{
    uint64_t pcb = 0;
    uint32_t flags = 0;
    if(get_thread_pcb_checked(td, &pcb) || !pcb)
        return 1;
    uint64_t p_flags = get_pcb_field_ptr(
        pcb, pcb_flags - (FWVER <= 0x270 ? 0x38 : 0));
    if(copy_u32_from_kernel(&flags, p_flags))
        return 1;
    *has_dbregs = !!(flags & PCB_DBREGS);
    return 0;
}

static int sud_slot_is_live_locked(const struct kstuff_sud_slot* slot)
{
    uint64_t live_proc = 0;
    uint64_t live_sv = 0;
    uint32_t live_pid = 0;
    uint64_t expected_sv = (slot->active == SUD_SLOT_ACTIVE_ON_REJECT)
        ? (uint64_t)sysentvec
        : shared_area.sud_sysentvec;
    if(kpeek64_checked(slot->td + td_proc, &live_proc)
    || live_proc != slot->proc
    || !sud_resolve_pid(live_proc, &live_pid)
    || live_pid != slot->pid
    || kpeek64_checked(live_proc + (uint64_t)p_sysent, &live_sv)
    || live_sv != expected_sv)
        return 0;
    if(slot->active == SUD_SLOT_ACTIVE_ON_REJECT)
    {
        int has_dbregs = 0;
        if(sud_thread_has_dbregs(slot->td, &has_dbregs) || !has_dbregs)
            return 0;
    }
    return 1;
}

static void sud_sweep_one_stale_locked(void)
{
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(!sud_slot_is_live_locked(&shared_area.sud_slots[i]))
        {
            sud_clear_slot_locked(i);
            break;
        }
    }
}

static int sud_has_other_mode_in_proc_locked(uint64_t proc, uint32_t pid,
                                             uint32_t other_active)
{
    for(size_t i = 0; i < sud_count_locked(); )
    {
        if(shared_area.sud_slots[i].active == other_active
        && shared_area.sud_slots[i].proc == proc
        && shared_area.sud_slots[i].pid == pid)
        {
            if(sud_slot_is_live_locked(&shared_area.sud_slots[i]))
                return 1;
            sud_clear_slot_locked(i);
            continue;
        }
        i++;
    }
    return 0;
}

int sud_query_caps(void)
{
    return __atomic_load_n(&shared_area.sud_reject_rip, __ATOMIC_RELAXED)
        ? KSTUFF_SUD_CAP_ON_REJECT : 0;
}

int sud_query_thread(uint64_t td)
{
    if(__atomic_load_n(&shared_area.sud_active_count, __ATOMIC_RELAXED) == 0)
        return 0;

    td = sud_resolve_td(td);
    uint64_t proc = sud_resolve_proc(td);
    uint32_t pid = 0;
    int have_pid = sud_resolve_pid(proc, &pid);
    int active = 0;
    sud_lock();
    uint64_t current_sv = 0;
    int have_sv = proc && !kpeek64_checked(proc + (uint64_t)p_sysent,
                                            &current_sv);
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].active && shared_area.sud_slots[i].td == td)
        {
            int is_on_reject =
                (shared_area.sud_slots[i].active == SUD_SLOT_ACTIVE_ON_REJECT);
            uint64_t expected_sv = is_on_reject
                ? (uint64_t)sysentvec
                : shared_area.sud_sysentvec;
            int dbregs_ok = 1;
            if(is_on_reject)
            {
                int has_dbregs = 0;
                if(sud_thread_has_dbregs(td, &has_dbregs) || !has_dbregs)
                    dbregs_ok = 0;
            }
            if(have_pid && have_sv && dbregs_ok && current_sv == expected_sv
            && shared_area.sud_slots[i].proc == proc
            && shared_area.sud_slots[i].pid == pid)
                active = 1;
            else if(have_pid && have_sv)
                sud_clear_slot_locked(i);
            break;
        }
    }
    sud_unlock();
    return active;
}

/* Clear only DR0 and its DR7 control bits, preserving any DR1-DR3 debugger
 * breakpoints.  Clears PCB_DBREGS only when no other DR enable bits remain. */
static int sud_disarm_dr0_checked(void)
{
    enum {
        DR7_DR0_MASK = 0x000f0003ull,
        DR7_OTHER_ENABLE_MASK = 0x000000fcull,
    };
    struct dbgregs_snapshot snapshot;
    if(snapshot_current_dbgregs_checked(&snapshot))
        return 1;
    if(!snapshot.had_dbregs)
        return 0;

    uint64_t dr[6];
    for(size_t i = 0; i < 6; i++)
        dr[i] = snapshot.dr[i];
    dr[0] = 0;
    dr[5] &= ~DR7_DR0_MASK;
    int keep_dbregs = !!(dr[5] & DR7_OTHER_ENABLE_MASK);
    if(!keep_dbregs)
        dr[5] = 0;
    return restore_dbgregs_state_checked_at(snapshot.p_pcb_flags,
                                            snapshot.flags_value,
                                            dr, keep_dbregs);
}

static int sud_set_dispatch_on_reject(uint64_t td, uint64_t allow_start,
                                      uint64_t allow_len, uint64_t selector,
                                      uint64_t handler)
{
    enum { DR7_DR0_MASK = 0x000f0003ull };
    uint64_t reject_rip = __atomic_load_n(&shared_area.sud_reject_rip,
                                          __ATOMIC_ACQUIRE);
    if(!reject_rip)
        return EOPNOTSUPP;

    uint64_t proc = sud_resolve_proc(td);
    uint32_t pid = 0;
    if(!proc || !sud_resolve_pid(proc, &pid))
        return EFAULT;

    /* Pre-check process sysentvec before touching debug registers. */
    uint64_t cur_sv = 0;
    if(kpeek64_checked(proc + (uint64_t)p_sysent, &cur_sv))
        return EFAULT;
    if(cur_sv != (uint64_t)sysentvec)
        return EPERM;

    /* Snapshot and install DR0 outside sud_lock() (write_dbgregs_checked yields),
     * BEFORE publishing the slot so a concurrent sweep cannot race with setup. */
    struct dbgregs_snapshot snapshot;
    if(snapshot_current_dbgregs_checked(&snapshot))
        return EFAULT;
    if(snapshot.had_dbregs && (snapshot.dr[5] & 0x3ull)
    && snapshot.dr[0] != reject_rip)
        return EBUSY;

    uint64_t dr[6];
    for(size_t i = 0; i < 6; i++)
        dr[i] = snapshot.had_dbregs ? snapshot.dr[i] : 0;
    dr[0] = reject_rip;
    dr[5] = (dr[5] & ~DR7_DR0_MASK) | SUD_DR7_EXEC_DR0;
    if(install_dbgregs_checked(dr, &snapshot))
        return EFAULT;

    uint64_t allow_end = allow_start + allow_len;
    int err = ENOMEM;

    sud_lock();
    if(kpeek64_checked(proc + (uint64_t)p_sysent, &cur_sv))
    {
        err = EFAULT;
        goto out_locked;
    }
    if(cur_sv != (uint64_t)sysentvec
    || sud_has_other_mode_in_proc_locked(proc, pid, SUD_SLOT_ACTIVE_SYSENT))
    {
        err = EPERM;
        goto out_locked;
    }

    size_t match_idx = SHARED_SUD_SLOTS;
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].td == td)
        {
            if(shared_area.sud_slots[i].proc == proc
            && shared_area.sud_slots[i].pid == pid
            && shared_area.sud_slots[i].active == SUD_SLOT_ACTIVE_ON_REJECT)
                match_idx = i;
            else
                sud_clear_slot_locked(i);
            break;
        }
    }

    if(match_idx == SHARED_SUD_SLOTS
    && sud_count_locked() == SHARED_SUD_SLOTS)
        sud_sweep_one_stale_locked();

    size_t idx = (match_idx < SHARED_SUD_SLOTS)
        ? match_idx : sud_count_locked();
    if(idx < SHARED_SUD_SLOTS)
    {
        int was_active = (match_idx < SHARED_SUD_SLOTS);
        sud_lookup_update_begin();
        shared_area.sud_slots[idx].td = td;
        shared_area.sud_slots[idx].proc = proc;
        shared_area.sud_slots[idx].pid = pid;
        shared_area.sud_slots[idx].allow_start = allow_start;
        shared_area.sud_slots[idx].allow_end = allow_end;
        shared_area.sud_slots[idx].selector = selector;
        shared_area.sud_slots[idx].handler = handler;
        shared_area.sud_slots[idx].active = SUD_SLOT_ACTIVE_ON_REJECT;
        if(!was_active)
            sud_publish_count_locked(idx + 1);
        sud_lookup_update_end();
        err = 0;
    }
out_locked:
    sud_unlock();
    if(err)
    {
        (void)restore_dbgregs_state_checked_at(snapshot.p_pcb_flags,
                                               snapshot.flags_value,
                                               snapshot.dr,
                                               snapshot.had_dbregs);
    }
    return err;
}

static int sud_clear_thread_checked(uint64_t td)
{
    if(__atomic_load_n(&shared_area.sud_active_count, __ATOMIC_RELAXED) == 0)
        return 0;

    td = sud_resolve_td(td);
    int is_on_reject = 0;
    sud_lock();
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].td == td)
        {
            if(shared_area.sud_slots[i].active == SUD_SLOT_ACTIVE_ON_REJECT)
                is_on_reject = 1;
            else
                sud_clear_slot_locked(i);
            break;
        }
    }
    sud_unlock();

    if(!is_on_reject)
        return 0;

    /* Disarm DR0 first; if hardware teardown fails, retain the slot so a
     * retry of KSTUFF_SUD_MODE_OFF can still clean it up. */
    if(sud_disarm_dr0_checked())
        return EFAULT;

    sud_lock();
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].td == td
        && shared_area.sud_slots[i].active == SUD_SLOT_ACTIVE_ON_REJECT)
        {
            sud_clear_slot_locked(i);
            break;
        }
    }
    sud_unlock();
    return 0;
}

int sud_set_dispatch(uint64_t td, uint64_t mode, uint64_t allow_start,
                     uint64_t allow_len, uint64_t selector, uint64_t handler)
{
    td = sud_resolve_td(td);
    if(mode == KSTUFF_SUD_MODE_OFF)
        return sud_clear_thread_checked(td);
    if(mode != KSTUFF_SUD_MODE_ON && mode != KSTUFF_SUD_MODE_ON_REJECT)
        return EINVAL;
    if(!is_valid_user_addr(handler))
        return EINVAL;
    if(allow_start >= SUD_USER_VA_LIMIT || allow_len > SUD_USER_VA_LIMIT - allow_start)
        return EINVAL;
    if(selector && !is_valid_user_addr(selector))
        return EINVAL;

    if(mode == KSTUFF_SUD_MODE_ON_REJECT)
        return sud_set_dispatch_on_reject(td, allow_start, allow_len,
                                          selector, handler);

    uint64_t allow_off = sud_dynlib_allow_offset(FWVER);
    if(!allow_off)
        return ENOSYS;

    uint64_t proc = sud_resolve_proc(td);
    uint32_t pid = 0;
    if(!proc || !sud_resolve_pid(proc, &pid))
        return EFAULT;

    uint64_t p_dynlib = 0;
    if(kpeek64_checked(proc + SUD_PROC_DYNLIB_OFF, &p_dynlib) || !p_dynlib)
        return EFAULT;

    uint64_t sud_sv = __atomic_load_n(&shared_area.sud_sysentvec, __ATOMIC_RELAXED);
    if(!sud_sv)
        return ENOSYS;

    uint64_t allow_end = allow_start + allow_len;
    int err = ENOMEM;

    sud_lock();
    /* Serialize registration and the process-wide pointer change.  In
     * particular, another thread must not observe a published sysentvec
     * before its SUD slot is ready. */
    uint64_t cur_sv = 0;
    uint32_t native_before = 0;
    if(kpeek64_checked(proc + (uint64_t)p_sysent, &cur_sv)
    || copy_u32_from_kernel(&native_before, p_dynlib + allow_off))
    {
        err = EFAULT;
        goto out;
    }
    if((cur_sv != sud_sv && cur_sv != (uint64_t)sysentvec)
    || sud_has_other_mode_in_proc_locked(proc, pid, SUD_SLOT_ACTIVE_ON_REJECT))
    {
        err = EPERM;
        goto out;
    }

    size_t match_idx = SHARED_SUD_SLOTS;
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].td == td)
        {
            /* An exec or a reused thread address can leave an old slot
             * behind.  Reuse it only for the same live process image. */
            if(shared_area.sud_slots[i].proc == proc
            && shared_area.sud_slots[i].pid == pid && cur_sv == sud_sv)
                match_idx = i;
            else
            {
                sud_clear_slot_locked(i);
            }
            break;
        }
    }

    /* If the table is full, sweep stale slots whose thread/proc pointer was
     * freed or recycled by UMA after a signal kill or forced close (PS button). */
    if(match_idx == SHARED_SUD_SLOTS
    && sud_count_locked() == SHARED_SUD_SLOTS)
        sud_sweep_one_stale_locked();

    size_t idx = (match_idx < SHARED_SUD_SLOTS)
        ? match_idx : sud_count_locked();
    if(idx < SHARED_SUD_SLOTS)
    {
        int was_active = (match_idx < SHARED_SUD_SLOTS);
        struct kstuff_sud_slot old_slot = was_active
            ? shared_area.sud_slots[idx] : (struct kstuff_sud_slot){0};
        sud_lookup_update_begin();
        shared_area.sud_slots[idx].td = td;
        shared_area.sud_slots[idx].proc = proc;
        shared_area.sud_slots[idx].pid = pid;
        shared_area.sud_slots[idx].allow_start = allow_start;
        shared_area.sud_slots[idx].allow_end = allow_end;
        shared_area.sud_slots[idx].selector = selector;
        shared_area.sud_slots[idx].handler = handler;
        shared_area.sud_slots[idx].active = 1;
        if(!was_active)
            sud_publish_count_locked(idx + 1);
        sud_lookup_update_end();

        /* Keep the slot live while the process-wide fields are changing.
         * If either write fails, restore the original state before dropping
         * the slot.  If rollback itself fails, retain the slot so the
         * process cannot have an all-hooked table without a handler. */
        if((cur_sv != sud_sv
            && copy_u64_to_kernel(proc + (uint64_t)p_sysent, sud_sv))
        || copy_u32_to_kernel(p_dynlib + allow_off, 1))
        {
            int restored = !copy_u64_to_kernel(proc + (uint64_t)p_sysent, cur_sv);
            restored &= !copy_u32_to_kernel(p_dynlib + allow_off,
                                            native_before);
            if(restored)
            {
                if(was_active)
                {
                    sud_lookup_update_begin();
                    shared_area.sud_slots[idx] = old_slot;
                    sud_lookup_update_end();
                }
                else
                    sud_clear_slot_locked(idx);
            }
            err = EFAULT;
        }
        else
            err = 0;
    }
out:
    sud_unlock();
    return err;
}

void sud_clear_thread(uint64_t td)
{
    if(__atomic_load_n(&shared_area.sud_active_count, __ATOMIC_RELAXED) == 0)
        return;

    td = sud_resolve_td(td);
    int was_on_reject = 0;
    sud_lock();
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].td == td)
        {
            was_on_reject = (shared_area.sud_slots[i].active == SUD_SLOT_ACTIVE_ON_REJECT);
            sud_clear_slot_locked(i);
            break;
        }
    }
    sud_unlock();
    if(was_on_reject)
        (void)sud_disarm_dr0_checked();
}

void sud_clear_proc(uint64_t td)
{
    if(__atomic_load_n(&shared_area.sud_active_count, __ATOMIC_RELAXED) == 0)
        return;

    td = sud_resolve_td(td);
    uint64_t proc = sud_resolve_proc(td);
    uint32_t pid = 0;
    int have_pid = sud_resolve_pid(proc, &pid);
    sud_lock();
    for(size_t i = 0; i < sud_count_locked(); )
    {
        if(shared_area.sud_slots[i].td == td
            || (proc && shared_area.sud_slots[i].proc == proc
                && (!have_pid || shared_area.sud_slots[i].pid == pid)))
        {
            sud_clear_slot_locked(i);
        }
        else
            i++;
    }
    sud_unlock();
}

/* A registered foreign syscall must never fall through to a native PS5
 * syscall when its selector or user stack is inaccessible. */
static inline int sud_reject_syscall(uint64_t* regs, int pop_retaddr)
{
    regs[RAX] = EFAULT;
    if(pop_retaddr)
        regs[RSP] += sizeof(uint64_t);
    regs[RIP] = (uint64_t)syscall_after;
    return 1;
}

static int sud_deliver_to_user_trampoline(uint64_t* regs, uint64_t frame,
                                          uint64_t tf_rip,
                                          const struct kstuff_sud_slot* slot,
                                          int pop_retaddr)
{
    struct kstuff_sud_context ctx;
    if(copy_from_kernel(&ctx, frame, 15 * sizeof(uint64_t)))
        return sud_reject_syscall(regs, pop_retaddr);
    if(copy_u64_from_kernel(&ctx.rflags, frame + iret_eflags)
    || copy_u64_from_kernel(&ctx.rsp, frame + iret_rsp))
        return sud_reject_syscall(regs, pop_retaddr);
    ctx.rip = tf_rip;

    /* PS5 fast_syscall moves userland R10 (4th syscall arg) into tf_rcx and
     * writes the 0x515ca11 sentinel into tf_r10; restore standard x86-64 ABI. */
    if(ctx.r10 == SUD_PS5_R10_SENTINEL)
        ctx.r10 = ctx.rcx;

    if(!is_valid_user_addr(ctx.rsp))
        return sud_reject_syscall(regs, pop_retaddr);

    uint64_t ctx_addr = (ctx.rsp - 128 - sizeof(ctx)) & ~0xfull;
    uint64_t entry_rsp = ctx_addr - sizeof(uint64_t);
    if(entry_rsp < SUD_USER_VA_MIN || entry_rsp >= ctx.rsp)
        return sud_reject_syscall(regs, pop_retaddr);

    uint64_t p_pcb_flags = 0;
    uint32_t pcb_flags_val = 0;
    if(get_current_pcb_flags_ptr_checked(&p_pcb_flags)
    || copy_u32_from_kernel(&pcb_flags_val, p_pcb_flags))
        return sud_reject_syscall(regs, pop_retaddr);

    if(copy_to_kernel(ctx_addr, &ctx, sizeof(ctx))
    || copy_to_kernel(entry_rsp, &tf_rip, sizeof(tf_rip)))
        return sud_reject_syscall(regs, pop_retaddr);

    if(copy_u32_to_kernel(p_pcb_flags, pcb_flags_val | PCB_FULL_IRET))
        return sud_reject_syscall(regs, pop_retaddr);
    if(copy_u64_to_kernel(frame + iret_rdi, ctx_addr)
    || copy_u64_to_kernel(frame + iret_rsp, entry_rsp)
    || copy_u64_to_kernel(frame + iret_rip, slot->handler))
    {
        (void)copy_u64_to_kernel(frame + iret_rdi, ctx.rdi);
        (void)copy_u64_to_kernel(frame + iret_rsp, ctx.rsp);
        (void)copy_u64_to_kernel(frame + iret_rip, ctx.rip);
        (void)copy_u32_to_kernel(p_pcb_flags, pcb_flags_val);
        return sud_reject_syscall(regs, pop_retaddr);
    }

    regs[RAX] = (uint64_t)(int64_t)SUD_EJUSTRETURN;
    if(pop_retaddr)
        regs[RSP] += sizeof(uint64_t);
    regs[RIP] = (uint64_t)syscall_after;
    return 1;
}

int try_dispatch_syscall_user(uint64_t* regs)
{
    size_t active = __atomic_load_n(&shared_area.sud_active_count,
                                    __ATOMIC_ACQUIRE);
    if(active == 0)
        return 0;

    /* The syscall trap already supplies the current thread in RDI. */
    uint64_t td = regs[RDI];
    /* With one SUD thread, other threads can bypass the shared lock.  A
     * stable even generation makes this a conservative negative check. */
    if(active == 1)
    {
        uint64_t seq = __atomic_load_n(&shared_area.sud_lookup_seq,
                                       __ATOMIC_SEQ_CST);
        if(!(seq & 1))
        {
            uint64_t only_td = __atomic_load_n(&shared_area.sud_single_td,
                                                __ATOMIC_RELAXED);
            size_t count = __atomic_load_n(&shared_area.sud_active_count,
                                            __ATOMIC_RELAXED);
            if(count == 1 && only_td != td
            && seq == __atomic_load_n(&shared_area.sud_lookup_seq,
                                      __ATOMIC_SEQ_CST))
                return 0;
        }
    }

    struct kstuff_sud_slot slot;
    int found = 0;
    sud_lock();
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].td == td)
        {
            slot = shared_area.sud_slots[i];
            found = 1;
            break;
        }
    }
    sud_unlock();

    if(!found || slot.active != SUD_SLOT_ACTIVE_SYSENT)
        return 0;

    /* Only a registered thread needs kernel process reads.  Errors in an
     * unrelated process must not turn its ordinary syscalls into EFAULT. */
    uint64_t cur_proc = sud_resolve_proc(td);
    uint32_t cur_pid = 0;
    if(!cur_proc || !sud_resolve_pid(cur_proc, &cur_pid))
        return sud_reject_syscall(regs, 1);
    if(slot.proc != cur_proc || slot.pid != cur_pid)
    {
        /* The td address was recycled after the registered thread exited. */
        sud_clear_thread(td);
        return 0;
    }

    uint64_t current_sv = 0;
    if(kpeek64_checked(cur_proc + (uint64_t)p_sysent, &current_sv))
        return sud_reject_syscall(regs, 1);
    if(current_sv != shared_area.sud_sysentvec)
    {
        /* A successful exec installed the new image's native sysentvec. */
        sud_clear_thread(td);
        return 0;
    }

    uint64_t frame = 0;
    if(kpeek64_checked(td + td_frame, &frame))
        return sud_reject_syscall(regs, 1);

    uint64_t tf_rip = 0;
    if(copy_u64_from_kernel(&tf_rip, frame + iret_rip))
        return sud_reject_syscall(regs, 1);

    if(tf_rip >= slot.allow_start && tf_rip < slot.allow_end)
        return 0;

    /* Never intercept SYS_sigreturn (417 / 0x1a1) from the kernel-mapped
     * userland sigcode trampoline (top of user VA, outside libkernel). */
    uint64_t tf_rax = 0;
    if(!copy_u64_from_kernel(&tf_rax, frame + iret_rax)
    && (uint32_t)tf_rax == 417
    && tf_rip >= 0x7e0000000ull && tf_rip < 0x800000000ull)
        return 0;

    if(slot.selector)
    {
        uint8_t sel = 0;
        if(copy_from_kernel(&sel, slot.selector, sizeof(sel)))
            return sud_reject_syscall(regs, 1);
        if(sel == 0)
            return 0;
    }

    return sud_deliver_to_user_trampoline(regs, frame, tf_rip, &slot, 1);
}

int try_handle_sud_debug_trap(uint64_t* regs)
{
    uint64_t reject_rip = __atomic_load_n(&shared_area.sud_reject_rip,
                                          __ATOMIC_ACQUIRE);
    if(!reject_rip || regs[RIP] != reject_rip)
        return 0;

    if(__atomic_load_n(&shared_area.sud_active_count, __ATOMIC_ACQUIRE) == 0)
        return 0;

    uint64_t td = 0;
    if(copy_current_thread_from_pcpu_cached(&td) || !td)
        return 0;

    struct kstuff_sud_slot slot;
    int found = 0;
    sud_lock();
    for(size_t i = 0; i < sud_count_locked(); i++)
    {
        if(shared_area.sud_slots[i].td == td)
        {
            slot = shared_area.sud_slots[i];
            found = 1;
            break;
        }
    }
    sud_unlock();

    if(!found || slot.active != SUD_SLOT_ACTIVE_ON_REJECT)
        return 0;

    uint64_t cur_proc = sud_resolve_proc(td);
    uint32_t cur_pid = 0;
    if(!cur_proc || !sud_resolve_pid(cur_proc, &cur_pid))
        return 0;
    if(slot.proc != cur_proc || slot.pid != cur_pid)
    {
        sud_clear_thread(td);
        return 0;
    }

    uint64_t current_sv = 0;
    if(kpeek64_checked(cur_proc + (uint64_t)p_sysent, &current_sv)
    || current_sv != (uint64_t)sysentvec)
    {
        sud_clear_thread(td);
        return 0;
    }

    uint64_t frame = 0;
    uint64_t tf_rip = 0;
    if(kpeek64_checked(td + td_frame, &frame) || !frame
    || copy_u64_from_kernel(&tf_rip, frame + iret_rip))
        return sud_reject_syscall(regs, 0);

    if(tf_rip >= slot.allow_start && tf_rip < slot.allow_end)
        return 0;

    if(slot.selector)
    {
        uint8_t sel = 0;
        if(copy_from_kernel(&sel, slot.selector, sizeof(sel)))
            return sud_reject_syscall(regs, 0);
        if(sel == 0)
            return 0;
    }

    return sud_deliver_to_user_trampoline(regs, frame, tf_rip, &slot, 0);
}
