//=============================================================================
//  MuseScore
//  Music Composition & Notation
//
//  Copyright (C) 2012 Werner Schweer
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU General Public License version 2
//  as published by the Free Software Foundation and appearing in
//  the file LICENCE.GPL
//=============================================================================

#include "audio.h"
#include "score.h"
#include "undo.h"
#include "xml.h"

namespace Ms {

//---------------------------------------------------------
//   Audio
//---------------------------------------------------------

Audio::Audio()
      {
      }

class ChangeAudioMix : public UndoCommand {
      MasterScore* score;
      AudioMix mix;

      void flip(EditData*) override {
            Audio* audio = score->audio();
            const AudioMix before = audio->mix();
            audio->setMix(mix);
            if (before.solo != mix.solo)
                  score->updateSoloMute();
            mix = before;
            }

   public:
      ChangeAudioMix(MasterScore* s, AudioMix value) : score(s), mix(value) {}
      UNDO_NAME("ChangeAudioMix")
      };

void Audio::undoChangeMix(MasterScore* score, AudioMix value)
      {
      if (!(mix() == value))
            score->undo(new ChangeAudioMix(score, value));
      }

void Audio::setMix(AudioMix value)
      {
      _mix.store(value);
      emit mixChanged();
      }

std::array<float, 2> Audio::gains(AudioTrackOverride mode) const
      {
      if (mode == AudioTrackOverride::Mute)
            return {};
      AudioMix m = mix();
      if (mode == AudioTrackOverride::Solo)
            m.mute = false;
      return m.gains(mode == AudioTrackOverride::Mixer && _soloMute.load());
      }

std::array<float, 2> AudioMix::gains(bool soloMute) const
      {
      const float level = mute || soloMute ? 0.f : volume / 100.f;
      return { level * std::min(1.f, (127 - pan) / 63.f), level * std::min(1.f, pan / 64.f) };
      }

//---------------------------------------------------------
//   read
//---------------------------------------------------------

PlayMode Audio::read(XmlReader& e, PlayMode defaultMode)
      {
      const int mode = e.intAttribute("playMode", int(defaultMode));
      AudioMix m;
      while (e.readNextStartElement()) {
            if (e.name() == "path")
                  _path = e.readElementText();
            else if (e.name() == "volume")
                  m.volume = qBound(0, e.readInt(), 127);
            else if (e.name() == "pan")
                  m.pan = qBound(0, e.readInt(), 127);
            else if (e.name() == "mute")
                  m.mute = e.readInt() != 0;
            else if (e.name() == "solo")
                  m.solo = e.readInt() != 0;
            else if (e.name() == "data")
                  _data = QByteArray::fromBase64(e.readElementText().toLatin1());
            else
                  e.unknown();
            }
      setMix(m);
      return mode >= int(PlayMode::SYNTHESIZER) && mode <= int(PlayMode::SYNTHESIZER_AND_AUDIO)
             ? PlayMode(mode) : defaultMode;
      }

//---------------------------------------------------------
//   write
//---------------------------------------------------------

void Audio::write(XmlWriter& xml, PlayMode mode, bool inlineData) const
      {
      xml.stag(QString("AudioTrack playMode=\"%1\"").arg(int(mode)));
      xml.tag("path", _path);
      const AudioMix m = mix();
      xml.tag("volume", int(m.volume), 100);
      xml.tag("pan", int(m.pan), 64);
      xml.tag("mute", m.mute, false);
      xml.tag("solo", m.solo, false);
      if (inlineData)
            xml.tag("data", QString::fromLatin1(_data.toBase64()));
      xml.etag();
      }

}

