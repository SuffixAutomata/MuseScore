// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef MS_PLAYBACKPREROLL_H
#define MS_PLAYBACKPREROLL_H

#include <vector>
#include <QLoggingCategory>

#include "audio/midi/event.h"

namespace Ms {
Q_DECLARE_LOGGING_CATEGORY(preRollLog)
class MasterScore;
class MidiRenderer;
class MasterSynthesizer;
class Synthesizer;

// Apply the same mute, note-off and restrike rules to audible and silent playback.
template<typename Send>
bool dispatchPlaybackEvent(const NPlayEvent& event, Send send, AudioTrackOverride mode = AudioTrackOverride::Mixer)
      {
      const int type = event.type();
      if (type == ME_NOTEON) {
            if (event.isMuted(mode))
                  return false;
            if (event.discard()) { // ignore noteoff but restrike noteon
                  if (!event.velo())
                        return false;
                  send(NPlayEvent(ME_NOTEON, event.channel(), event.pitch(), 0));
                  }
            }
      else if (type != ME_CONTROLLER && type != ME_PITCHBEND && type != ME_AFTERTOUCH && type != ME_POLYAFTER)
            return false;
      send(event);
      return type == ME_NOTEON;
      }

//---------------------------------------------------------
//   PlaybackPreRoll
//    Prepared from score events on the GUI thread, consumed by the synth on
//    the audio thread. Frames are relative to the start of the lookback.
//---------------------------------------------------------

class PlaybackPreRoll {
      struct Event {
            int frame;
            Synthesizer* synth;
            PlayEvent event;
            };
      std::vector<Event> history;
      std::vector<Synthesizer*> engines;
      qint64 elapsedNs = 0;
      bool started = false;
      bool ready = false;
      bool enterVoiceBanks(bool restart);
      int endFrame = 0;
      size_t setupCount = 0;
      size_t index = 0;
      int frame = 0;

   public:
      static int firstUtick(MasterScore& score, int targetUtick);
      bool prepare(MasterScore& score, const MidiRenderer& midi, const EventMap& events,
                   const MasterSynthesizer& synth, int targetUtick);
      // Returns true when finished (including an unavailable instrument).
      bool render(unsigned framesPerPeriod);
      bool isReady() const { return ready; }
      bool reachedTimeLimit() const;
      double elapsedMs() const { return elapsedNs / 1000000.0; }
      bool activate();
      };

} // namespace Ms

#endif
