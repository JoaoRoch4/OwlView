// SPDX-License-Identifier: BSD-3-Clause

#include "animations.h"

#include <algorithm>

namespace owl::presentation::style {

/** Out of line, so each class's vtable lives here. */
Animations::~Animations() = default;
SlideAnim::~SlideAnim() = default;
WindowSlideAnim::~WindowSlideAnim() = default;
PageAnim::~PageAnim() = default;
BarAnim::~BarAnim() = default;
RailAnim::~RailAnim() = default;
ControlsAnim::~ControlsAnim() = default;
IconAnim::~IconAnim() = default;
FadeAnim::~FadeAnim() = default;
SpinAnim::~SpinAnim() = default;
ScrollAnim::~ScrollAnim() = default;
TabAnim::~TabAnim() = default;
NoticeAnim::~NoticeAnim() = default;
ErrorNoticeAnim::~ErrorNoticeAnim() = default;
ToastAnim::~ToastAnim() = default;
ReturnOfferAnim::~ReturnOfferAnim() = default;
RestartOfferAnim::~RestartOfferAnim() = default;
GestureAnim::~GestureAnim() = default;
RubAnim::~RubAnim() = default;
PaceAnim::~PaceAnim() = default;
SearchPaceAnim::~SearchPaceAnim() = default;
ScrubPaceAnim::~ScrubPaceAnim() = default;
ThumbCheckPaceAnim::~ThumbCheckPaceAnim() = default;

int Animations::durationFor(bool entering) const {
  return entering ? duration() : exitDuration();
}

QEasingCurve Animations::curveFor(bool entering) const {
  return entering ? enterCurve() : exitCurve();
}

int ToastAnim::waitFor(int length) const {
  constexpr int kBase = 2000;
  constexpr int kPerCharacter = 25;
  return std::clamp(kBase + (length * kPerCharacter), waitDuration(),
                    longestWait());
}

}  // namespace owl::presentation::style

#include "moc_animations.cpp"  // IWYU pragma: keep
