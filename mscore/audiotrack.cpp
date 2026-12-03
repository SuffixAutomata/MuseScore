// SPDX-License-Identifier: GPL-2.0-only

#include "audiotrack.h"

#include <algorithm>

namespace Ms {

static size_t readOgg(void* dest, size_t size, size_t count, void* source)
      {
      auto& buffer = *static_cast<QBuffer*>(source);
      if (!size)
            return 0;
      count = std::min(count, size_t(buffer.bytesAvailable()) / size);
      const qint64 read = buffer.read(static_cast<char*>(dest), count * size);
      return read > 0 ? size_t(read) / size : 0;
      }

static int seekOgg(void* source, ogg_int64_t offset, int whence)
      {
      auto& buffer = *static_cast<QBuffer*>(source);
      qint64 base;
      switch (whence) {
            case SEEK_SET: base = 0; break;
            case SEEK_CUR: base = buffer.pos(); break;
            case SEEK_END: base = buffer.size(); break;
            default: return -1;
            }
      return offset >= -base && offset <= buffer.size() - base && buffer.seek(base + offset) ? 0 : -1;
      }

static long tellOgg(void* source)
      {
      return static_cast<long>(static_cast<QBuffer*>(source)->pos());
      }

AudioTrack::~AudioTrack()
      {
      if (opened)
            ov_clear(&file);
      }

std::unique_ptr<AudioTrack> AudioTrack::open(const QByteArray& data)
      {
      std::unique_ptr<AudioTrack> track(new AudioTrack);
      track->source.setData(data);
      track->source.open(QIODevice::ReadOnly);
      const ov_callbacks callbacks = { readOgg, seekOgg, nullptr, tellOgg };
      if (ov_open_callbacks(&track->source, &track->file, nullptr, 0, callbacks) != 0)
            return nullptr;
      track->opened = true;
      const vorbis_info* info = ov_info(&track->file, 0);
      if (!info || info->channels < 1 || info->channels > 2 || info->rate <= 0)
            return nullptr;
      track->channels = info->channels;
      track->sourceRate = info->rate;
      for (int link = 1; link < ov_streams(&track->file); ++link) {
            info = ov_info(&track->file, link);
            if (!info || info->rate != track->sourceRate || info->channels != track->channels)
                  return nullptr;
            }
      track->length = ov_pcm_total(&track->file, -1);
      if (track->length <= 0)
            return nullptr;
      return track;
      }

AudioTrack::StereoFrame AudioTrack::readFrame()
      {
      if (blockPos == blockSize) {
            int link;
            blockSize = ov_read_float(&file, &block, 1024, &link);
            blockPos = 0;
            if (blockSize <= 0) {
                  blockSize = 0;
                  // At EOF only the previously buffered sample is left to mix.
                  framesLeft = std::min<ogg_int64_t>(framesLeft, 1);
                  return {};
                  }
            }
      const int i = blockPos++;
      return { block[0][i], block[channels - 1][i] };
      }

void AudioTrack::seek(double seconds, int outputRate)
      {
      framesLeft = 0;
      const double pos = seconds * sourceRate;
      if (outputRate <= 0 || !(pos >= 0 && pos < length))
            return;
      const auto frame = static_cast<ogg_int64_t>(pos);
      if (ov_pcm_seek(&file, frame) != 0)
            return;
      framesLeft = length - frame;
      blockSize = blockPos = 0;
      phase = pos - frame;
      step = double(sourceRate) / outputRate;
      current = readFrame();
      next = readFrame();
      }

void AudioTrack::mix(unsigned frames, float* stereo, float gain, std::array<float, 2> levels)
      {
      for (float& level : levels)
            level *= gain;
      for (unsigned i = 0; i < frames && framesLeft > 0; ++i) {
            for (int ch = 0; ch < 2; ++ch)
                  *stereo++ += levels[ch] * (current[ch] + float(phase) * (next[ch] - current[ch]));
            phase += step;
            while (phase >= 1.0 && framesLeft > 0) {
                  phase -= 1.0;
                  --framesLeft;
                  current = next;
                  if (framesLeft > 0)
                        next = readFrame();
                  }
            }
      }

} // namespace Ms
