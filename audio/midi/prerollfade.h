// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef MS_PREROLLFADE_H
#define MS_PREROLLFADE_H

namespace Ms {

// Fade a carried voice in over 16 output frames, with zero slope at both ends.
class PreRollFade {
      static constexpr int lastFrame = 15;
      int frame = lastFrame;

   public:
      void start() { frame = 0; }
      void reset() { frame = lastFrame; }
      float apply(float sample) {
            if (frame == lastFrame)
                  return sample;
            const float t = float(frame++) / lastFrame;
            return sample * (t * t * (3.0f - 2.0f * t));
            }
      };

}
#endif
