// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
namespace ufg {
constexpr unsigned MobileThroughFlag = 1024, MobileClearFlag = 2048;
constexpr unsigned MobileDrivenFlag = 4096, MobileLoftFlag = 16384;
// 2027.56: the shot button pulled to the side: the "cannon" (strike.hpp).
constexpr unsigned MobilePowerShotFlag = 8192;
// 2027.47: a penalty / free kick drawn with the swipe; the kick's touch frame applies its flight.
constexpr unsigned MobileSwipeShotFlag = 1u << 24;
// 2027.58: with "Special" (64): the sprint button was swiped up, a rainbow flick (feint.hpp).
constexpr unsigned MobileFlickFlag = 32768;
constexpr unsigned MobilePassFlags =
    MobileThroughFlag | MobileClearFlag | MobileDrivenFlag | MobileLoftFlag | MobilePowerShotFlag;
}
