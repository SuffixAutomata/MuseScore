// SPDX-License-Identifier: GPL-2.0-only

#ifndef MSCORE_AUDIOTRACK_H
#define MSCORE_AUDIOTRACK_H

#include <QBuffer>
#include <array>
#include <memory>
#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>

namespace Ms {

// A seekable decoder for the recording embedded in a score.
class AudioTrack {
      using StereoFrame = std::array<float, 2>;
      QBuffer source;
      OggVorbis_File file {};
      bool opened = false;
      int channels = 0;
      long sourceRate = 0;
      ogg_int64_t length = 0;
      float** block = nullptr;
      int blockSize = 0;
      int blockPos = 0;
      StereoFrame current {};
      StereoFrame next {};
      double phase = 0.0;
      double step = 0.0;
      ogg_int64_t framesLeft = 0;

      AudioTrack() = default;
      StereoFrame readFrame();

   public:
      ~AudioTrack();
      static std::unique_ptr<AudioTrack> open(const QByteArray&);
      void seek(double seconds, int outputRate);
      void mix(unsigned frames, float* stereo, float gain, std::array<float, 2> levels = { 1.f, 1.f });
      };

} // namespace Ms
#endif
