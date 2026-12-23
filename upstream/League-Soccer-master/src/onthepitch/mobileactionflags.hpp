// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
namespace ufg {
constexpr unsigned MobileThroughFlag = 1024, MobileClearFlag = 2048;
constexpr unsigned MobileDrivenFlag = 4096, MobileLoftFlag = 16384;
// 2027.56: the shot button pulled to the side: the "cannon" (strike.hpp).
constexpr unsigned MobilePowerShotFlag = 8192;
// 2027.60: with a finesse shot these pass flags say which way the thumb wants the ball to bend, as
// the shooter sees it, and that it wants all the curl he has.
constexpr unsigned MobileBendLeftFlag = MobileThroughFlag, MobileBendRightFlag = MobileDrivenFlag;
constexpr unsigned MobileFullCurlFlag = MobileLoftFlag;
// 2027.47: a penalty / free kick drawn with the swipe; the kick's touch frame applies its flight.
constexpr unsigned MobileSwipeShotFlag = 1u << 24;
constexpr unsigned MobileSlideFlag = 32768;  // 2027.60: a tap of the sliding tackle
constexpr unsigned MobilePassFlags =
    MobileThroughFlag | MobileClearFlag | MobileDrivenFlag | MobileLoftFlag | MobilePowerShotFlag;
}
