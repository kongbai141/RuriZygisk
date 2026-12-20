/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * RuriZygisk NS-EL2 Hypervisor Companion Module (`el2/ruri_zygisk.c`).
 *
 * Provides EL2 lifecycle coordination, Zygote fork & specialization telemetry,
 * and authenticated EL0 <-> NS-EL2 status reporting (`BRK #0x51E0`).
 */

#include "el2_module.h"

#define RURI_ZYGISK_ABI_VERSION   1U
#define RURI_ZYGISK_BRK_IMM       0x51E0U
#define RURI_ZYGISK_COOKIE        0x525552495A59474BU /* 'RURIZYGK' */

enum ruri_zygisk_hcall_op {
    RURI_ZYGISK_HCALL_PING        = 1U,
    RURI_ZYGISK_HCALL_ZYGOTE_UP   = 2U,
    RURI_ZYGISK_HCALL_FORK_EVENT  = 3U,
    RURI_ZYGISK_HCALL_CLEAN_UNMAP = 4U,
};

enum ruri_zygisk_rpc_cmd {
    RURI_ZYGISK_CMD_GET_STATUS = 1U,
    RURI_ZYGISK_CMD_RESET_STAT = 2U,
};

struct ruri_zygisk_status {
    __u32 abi_version;
    __u32 zygote64_pid;
    __u32 system_server_pid;
    __u32 modules_count;
    __u64 total_app_forks;
    __u64 total_clean_unmaps;
};

static const struct rurihv_el2_mod_api *g_api;
static volatile __u32 g_lock;
static struct ruri_zygisk_status g_status;

static inline void zyg_lock(void)
{
#if defined(__aarch64__)
    __u32 tmp, val;
    __asm__ volatile(
        "sevl\n"
        "1: wfe\n"
        "2: ldaxr %w0, [%2]\n"
        "   cbnz  %w0, 1b\n"
        "   mov   %w0, #1\n"
        "   stxr  %w1, %w0, [%2]\n"
        "   cbnz  %w1, 2b\n"
        : "=&r"(val), "=&r"(tmp)
        : "r"(&g_lock)
        : "memory");
#else
    g_lock = 1U;
#endif
}

static inline void zyg_unlock(void)
{
#if defined(__aarch64__)
    __asm__ volatile("stlr wzr, [%0]" :: "r"(&g_lock) : "memory");
#else
    g_lock = 0U;
#endif
}

static inline bool is_from_el1(const struct user_pt_regs *regs)
{
    return ((regs->pstate & 0x10ULL) == 0ULL) &&
           (((regs->pstate & 0xFULL) == 0x4ULL) ||
            ((regs->pstate & 0xFULL) == 0x5ULL));
}

static bool ruri_zygisk_on_trap(struct user_pt_regs *regs, __u64 esr, __u64 far_val)
{
    __u32 ec = (__u32)((esr >> 26) & 0x3FULL);
    __u32 imm16 = (__u32)(esr & 0xFFFFULL);

    (void)far_val;
    if (ec != 0x3CU || imm16 != RURI_ZYGISK_BRK_IMM || is_from_el1(regs))
        return false;

    if (regs->regs[7] != RURI_ZYGISK_COOKIE) {
        if (g_api)
            g_api->reflect_sync_to_el1(regs, esr);
        return true;
    }

    zyg_lock();
    switch ((__u32)regs->regs[6]) {
    case RURI_ZYGISK_HCALL_PING:
        regs->regs[0] = RURI_ZYGISK_ABI_VERSION;
        break;
    case RURI_ZYGISK_HCALL_ZYGOTE_UP:
        g_status.zygote64_pid = (__u32)regs->regs[0];
        g_status.modules_count = (__u32)regs->regs[1];
        regs->regs[0] = 0ULL;
        break;
    case RURI_ZYGISK_HCALL_FORK_EVENT:
        if (regs->regs[1] != 0ULL)
            g_status.system_server_pid = (__u32)regs->regs[0];
        else
            g_status.total_app_forks++;
        regs->regs[0] = 0ULL;
        break;
    case RURI_ZYGISK_HCALL_CLEAN_UNMAP:
        g_status.total_clean_unmaps++;
        regs->regs[0] = 0ULL;
        break;
    default:
        regs->regs[0] = (__u64)-22LL;
        break;
    }
    zyg_unlock();

    regs->pc += 4ULL;
    return true;
}

static __s64 ruri_zygisk_on_call(__u32 cmd,
                                 const __u64 args[4],
                                 __u64 out_result[2],
                                 __u8 *aux_buf,
                                 __u32 aux_len)
{
    (void)args;
    out_result[0] = 0ULL;
    out_result[1] = 0ULL;

    if (cmd == RURI_ZYGISK_CMD_GET_STATUS) {
        __u8 *dst = aux_buf;
        const __u8 *src = (const __u8 *)&g_status;
        if (aux_buf && aux_len >= sizeof(g_status)) {
            zyg_lock();
            for (__u32 i = 0; i < sizeof(g_status); ++i)
                dst[i] = src[i];
            out_result[0] = g_status.zygote64_pid;
            out_result[1] = g_status.total_app_forks;
            zyg_unlock();
            return 0;
        }
        zyg_lock();
        out_result[0] = g_status.zygote64_pid;
        out_result[1] = g_status.total_app_forks;
        zyg_unlock();
        return 0;
    }

    if (cmd == RURI_ZYGISK_CMD_RESET_STAT) {
        zyg_lock();
        g_status.total_app_forks = 0ULL;
        g_status.total_clean_unmaps = 0ULL;
        zyg_unlock();
        return 0;
    }

    return -22;
}

int el2_mod_init(const struct pkvm_module_ops *ops,
                 const struct rurihv_el2_mod_api *api)
{
    int rc;
    (void)ops;
    if (!api || api->abi_version != RURIHV_EL2_MOD_ABI_VERSION)
        return -22;

    g_api = api;
    g_lock = 0U;
    g_status.abi_version = RURI_ZYGISK_ABI_VERSION;
    g_status.zygote64_pid = 0U;
    g_status.system_server_pid = 0U;
    g_status.modules_count = 0U;
    g_status.total_app_forks = 0ULL;
    g_status.total_clean_unmaps = 0ULL;

    rc = api->register_trap_hook(api->mod_id, ruri_zygisk_on_trap);
    if (rc != 0) {
        g_api = 0;
        return rc;
    }
    rc = api->register_call_hook(api->mod_id, ruri_zygisk_on_call);
    if (rc != 0) {
        api->unregister_trap_hook(api->mod_id);
        g_api = 0;
        return rc;
    }
    return 0;
}

void el2_mod_exit(void)
{
    if (!g_api)
        return;
    g_api->unregister_call_hook(g_api->mod_id);
    g_api->unregister_trap_hook(g_api->mod_id);
    g_api = 0;
}
