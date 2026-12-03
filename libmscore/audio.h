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

#ifndef __AUDIO_H__
#define __AUDIO_H__

#include "audio/midi/event.h"

#include <array>
#include <atomic>
#include <QObject>

namespace Ms {

enum class PlayMode : char;
class MasterScore;
class XmlWriter;
class XmlReader;

//---------------------------------------------------------
//   Audio
//---------------------------------------------------------

struct AudioMix {
      quint8 volume = 100;    // percent, unity at 100
      quint8 pan = 64;        // stereo balance, 0 left to 127 right
      bool mute = false;
      bool solo = false;

      AudioTrackOverride specialPlayOverride(bool instrumentSolo) const {
            return mute || instrumentSolo ? AudioTrackOverride::Solo : AudioTrackOverride::Mute;
            }
      std::array<float, 2> gains(bool soloMute) const;

      bool operator==(const AudioMix& other) const {
            return volume == other.volume && pan == other.pan && mute == other.mute && solo == other.solo;
            }
      };

class Audio : public QObject {
      Q_OBJECT
      std::atomic<AudioMix> _mix { AudioMix{} };
      std::atomic<bool> _soloMute { false };
      QString _path;
      QByteArray _data;

   public:
      Audio();
      const QString& path() const        { return _path; }
      void setPath(const QString& s)     { _path = s;    }
      const QByteArray& data() const     { return _data; }
      void setData(const QByteArray& ba) { _data = ba;   }

      AudioMix mix() const { return _mix.load(); }
      void setMix(AudioMix);
      void undoChangeMix(MasterScore*, AudioMix);
      void setSoloMute(bool mute) { _soloMute.store(mute); }
      std::array<float, 2> gains(AudioTrackOverride = AudioTrackOverride::Mixer) const;

   signals:
      void mixChanged();

   public:
      PlayMode read(XmlReader&, PlayMode defaultMode);
      void write(XmlWriter&, PlayMode, bool inlineData) const;
      };


}     // namespace Ms
#endif

