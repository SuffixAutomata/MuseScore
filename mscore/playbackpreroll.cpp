// SPDX-License-Identifier: GPL-2.0-or-later

#include "playbackpreroll.h"

#include <algorithm>
#include <set>
#include <tuple>
#include <QElapsedTimer>

#include "audio/midi/msynthesizer.h"
#include "audio/midi/synthesizer.h"
#include "libmscore/rendermidi.h"
#include "libmscore/score.h"

namespace Ms {
Q_LOGGING_CATEGORY(preRollLog, "mscore.playback.preroll", QtWarningMsg)

static constexpr double preRollSeconds = 2.0;
static constexpr int maxPreRollAttacks = 48;
// Each attack may sustain to the cursor. Bound their combined sample frames
// as well as their count: twelve notes ringing for a second take roughly
// the same synth work as one note ringing for twelve seconds.
static constexpr qint64 maxNoteFrames = 12 * 44100;
static constexpr size_t maxPreRollEvents = 4096;
static constexpr qint64 maxRenderNs = 100 * 1000000LL; // total speculative work per prediction

//---------------------------------------------------------
//   PlaybackPreRoll
//    Prepare the local synth's history on the GUI thread. External MIDI,
//    the piano display and the playback cursor start at the requested tick.
//---------------------------------------------------------

int PlaybackPreRoll::firstUtick(MasterScore& score, int targetUtick)
      {
      const double startTime = std::max(0.0, score.utick2utime(targetUtick) - preRollSeconds);
      int tick = qBound(0, score.utime2utick(startTime), targetUtick);
      if (tick < targetUtick && score.utick2utime(tick) < startTime)
            ++tick;
      return tick;
      }

bool PlaybackPreRoll::prepare(MasterScore& score, const MidiRenderer& midi, const EventMap& events,
                              const MasterSynthesizer& synth, int targetUtick)
      {
      history.clear();
      engines.clear();
      started = ready = false;
      elapsedNs = 0;
      index = 0;
      frame = 0;
      auto skip = [targetUtick](const char* reason) {
            qCDebug(preRollLog, "tick %d skipped: %s", targetUtick, reason);
            return false;
            };
      const int windowStart = firstUtick(score, targetUtick);
      if (windowStart >= targetUtick)
            return skip("empty lookback");

      const int targetFrame = int(score.utick2utime(targetUtick) * MScore::sampleRate);
      const auto earliest = events.lower_bound(windowStart);
      const auto end = events.lower_bound(targetUtick);
      auto first = end;
      int attacks = 0;
      qint64 noteFrames = 0;
      while (first != earliest) {
            const auto groupEnd = first;
            const int tick = std::prev(first)->first;
            int groupAttacks = 0;
            do {
                  const auto& e = (--first)->second;
                  if (e.type() == ME_NOTEON && e.velo() && !e.isMuted())
                        ++groupAttacks;
                  } while (first != earliest && std::prev(first)->first == tick);
            if (!groupAttacks)
                  continue;
            const int onsetFrame = int(score.utick2utime(tick) * MScore::sampleRate);
            const qint64 groupFrames = qint64(groupAttacks) * (targetFrame - onsetFrame);
            // Give the most recent chord a chance even if the estimate is high.
            // Its patch may be cheap or its notes may release quickly.
            if (attacks + groupAttacks > maxPreRollAttacks || (attacks && noteFrames + groupFrames > maxNoteFrames)) {
                  first = groupEnd; // keep or omit the entire chord
                  break;
                  }
            attacks += groupAttacks;
            noteFrames += groupFrames;
            }
      if (!attacks)
            return skip("no eligible earlier attack within the limits");

      const int firstTick = first->first;
      const int firstFrame = std::max(int(score.utick2utime(firstTick) * MScore::sampleRate),
                                      targetFrame - int(preRollSeconds * MScore::sampleRate));
      endFrame = targetFrame - firstFrame;
      if (endFrame <= 0)
            return skip("empty sample interval");

      const auto backends = synth.synthesizer();
      std::vector<Synthesizer*> channels;
      for (const MidiMapping& mapping : score.midiMapping()) {
            const auto index = size_t(synth.index(mapping.articulation()->synti()));
            channels.push_back(index < backends.size() ? backends[index] : nullptr);
            }
      for (auto i = first; i != end; ++i) {
            const auto& e = i->second;
            if (e.type() == ME_NOTEON && e.velo() && !e.isMuted() && e.channel() < channels.size()) {
                  auto* engine = channels[e.channel()];
                  if (engine && engine->supportsPreRoll() && std::find(engines.begin(), engines.end(), engine) == engines.end())
                        engines.push_back(engine);
                  }
            }
      if (engines.empty())
            return skip("no participating sampler");
      auto append = [&](int frame, const NPlayEvent& event) {
            if (event.channel() < channels.size() && std::find(engines.begin(), engines.end(), channels[event.channel()]) != engines.end())
                  history.push_back({ frame, channels[event.channel()], event });
            };

      // Rewind channel setup as well as voices. A patch or pedal change
      // inside the window must take effect *after* the corresponding attacks.
      const auto sustain = midi.sustainBefore(firstTick, events);
      for (const MidiMapping& mapping : score.midiMapping()) {
            const Channel* channel = mapping.articulation();
            const int ch = channel->channel();
            append(0, NPlayEvent(ME_CONTROLLER, ch, CTRL_RESET_ALL_CTRL, 0));
            for (const auto& e : channel->initList()) {
                  if (e.type() != ME_INVALID)
                        append(0, NPlayEvent(e.type(), ch, e.dataA(), e.dataB()));
                  }
            append(0, NPlayEvent(ME_PITCHBEND, ch, 0, 64));
            }
      // Only the last dynamic and pitch-bend values matter before the first
      // attack. Keep the ordering of bank, program and parameter changes.
      const auto initCount = history.size();
      std::set<std::tuple<int, int, int>> seen;
      for (auto i = first; i != events.begin();) {
            const auto& e = (--i)->second;
            if (e.type() == ME_CONTROLLER) {
                  const int cc = e.controller();
                  if (cc == CTRL_SUSTAIN)
                        continue;
                  if ((cc == CTRL_MODULATION || cc == CTRL_BREATH || cc == CTRL_EXPRESSION)
                      && !seen.emplace(e.channel(), e.type(), cc).second)
                        continue;
                  }
            else if (e.type() == ME_PITCHBEND || e.type() == ME_AFTERTOUCH || e.type() == ME_POLYAFTER) {
                  const int key = e.type() == ME_POLYAFTER ? e.pitch() : 0;
                  if (!seen.emplace(e.channel(), e.type(), key).second)
                        continue;
                  }
            else
                  continue;
            append(0, e);
            if (history.size() > maxPreRollEvents)
                  return skip("controller setup exceeds the event limit");
            }
      std::reverse(history.begin() + initCount, history.end());
      for (size_t ch = 0; ch < channels.size() && ch < sustain.size(); ++ch)
            append(0, NPlayEvent(ME_CONTROLLER, ch, CTRL_SUSTAIN, sustain[ch]));

      setupCount = history.size();

      for (auto i = first; i != end; ++i) {
            const int frame = int(score.utick2utime(i->first) * MScore::sampleRate) - firstFrame;
            dispatchPlaybackEvent(i->second, [&](const NPlayEvent& e) {
                  append(qBound(0, frame, endFrame), e);
                  });
            if (history.size() > maxPreRollEvents)
                  return skip("history exceeds the event limit");
            }
      qCDebug(preRollLog, "tick %d planned: %d attacks, %.0f ms of history", targetUtick, attacks,
              1000.0 * endFrame / MScore::sampleRate);
      return true;
      }

//---------------------------------------------------------
//   PlaybackPreRoll::render
//    Only the audio thread drives the live synth. Yield between small DSP
//    blocks so a dense passage doesn't monopolize an audio callback.
//---------------------------------------------------------

bool PlaybackPreRoll::enterVoiceBanks(bool restart)
      {
      for (auto it = engines.begin(); it != engines.end(); ++it) {
            if (!(*it)->beginPreRoll(restart)) {
                  for (auto prev = engines.begin(); prev != it; ++prev)
                        (*prev)->endPreRoll(false);
                  return false;
                  }
            }
      return true;
      }

bool PlaybackPreRoll::render(unsigned framesPerPeriod)
      {
      QElapsedTimer timer;
      timer.start();
      const qint64 halfPeriod = qint64(framesPerPeriod) * 500000000 / MScore::sampleRate;
      const qint64 budgetNs = std::min({ halfPeriod, qint64(2000000), maxRenderNs - elapsedNs });
      if (!enterVoiceBanks(!started))
            return true;
      started = true;

      constexpr int block = 128;
      do {
            if (index == setupCount && frame == 0) {
                  for (auto* engine : engines)
                        engine->allSoundsOff(-1); // discard SFZ voices triggered by setup CCs
                  }
            if (index < history.size() && history[index].frame <= frame) {
                  const auto& e = history[index++];
                  e.synth->play(e.event);
                  }
            else if (frame < endFrame) {
                  const int next = index == history.size() ? endFrame : history[index].frame;
                  const int frames = std::min(next - frame, block);
                  float discard[block * 2] {}, fx1[block * 2] {}, fx2[block * 2] {};
                  for (auto* engine : engines)
                        engine->process(frames, discard, fx1, fx2);
                  frame += frames;
                  }
            else {
                  ready = true;
                  break;
                  }
            } while (timer.nsecsElapsed() < budgetNs);
      for (auto* engine : engines)
            engine->endPreRoll(false);
      elapsedNs += timer.nsecsElapsed();
      return ready || reachedTimeLimit();
      }

bool PlaybackPreRoll::reachedTimeLimit() const
      {
      return elapsedNs >= maxRenderNs;
      }

bool PlaybackPreRoll::activate()
      {
      if (!ready || !enterVoiceBanks(false))
            return false;
      ready = false;
      for (auto* engine : engines) {
            engine->endPreRoll(true);
            engine->setActive();
            }
      return true;
      }

} // namespace Ms
