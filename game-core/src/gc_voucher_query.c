/* The vouchers list (see gc/vouchers.h). */
#include "gc/vouchers.h"

bool gc_voucher_unlocked(const gc_system *sys, const gc_voucher_def *v) {
    if (!sys || !v) return false;
    if (v->trainer_type < 0) return sys->classic_voucher_unlocked;
    return gc_system_has_voucher_unlock(sys, v->trainer_type);
}
