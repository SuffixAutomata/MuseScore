// SPDX-License-Identifier: GPL-2.0-only

#include <QtTest/QtTest>
#include <sndfile.h>

#include "mtest/testutils.h"
#include "mscore/audiotrack.h"
#include "libmscore/audio.h"
#include "libmscore/instrument.h"
#include "libmscore/score.h"
#include "libmscore/undo.h"
#include "thirdparty/qzip/qzipreader_p.h"
#include "thirdparty/qzip/qzipwriter_p.h"

using namespace Ms;

class TestAudioTrack : public QObject, public MTest {
      Q_OBJECT
      QByteArray recording;

   private slots:
      void initTestCase()
            {
            initMTest();
            QTemporaryDir dir;
            const QString path = dir.filePath("pulse.ogg");
            SF_INFO info {};
            info.channels = 1;
            info.samplerate = 24000;
            info.format = SF_FORMAT_OGG | SF_FORMAT_VORBIS;
            SNDFILE* file = sf_open(QFile::encodeName(path), SFM_WRITE, &info);
            QVERIFY(file);
            std::vector<float> samples(info.samplerate);
            // A quarter-second tone starts half a second into the recording.
            for (int i = 12000; i < 18000; ++i)
                  samples[i] = 0.4f * std::sin(i * 0.09);
            QCOMPARE(sf_writef_float(file, samples.data(), samples.size()), sf_count_t(samples.size()));
            QCOMPARE(sf_close(file), 0);
            QFile input(path);
            QVERIFY(input.open(QIODevice::ReadOnly));
            recording = input.readAll();
            }

      void absolutePlayback()
            {
            QVERIFY(!AudioTrack::open("invalid"));
            auto track = AudioTrack::open(recording);
            QVERIFY(track);
            const int rate = 48000;
            // Start with a score signal and mix the mono track into both channels.
            std::vector<float> mix(rate * 2, 0.1f);
            track->seek(0, rate);
            track->mix(rate, mix.data(), 1.0f);
            QVERIFY(std::abs(mix[rate / 2] - 0.1f) < 0.001f);
            const int start = rate * 5 / 8;
            std::array<float, 2048> excerpt {};
            for (int repeat = 0; repeat < 2; ++repeat) {
                  track->seek(double(start) / rate, rate);
                  excerpt.fill(0.1f);
                  track->mix(excerpt.size() / 2, excerpt.data(), 1.0f);
                  QVERIFY(*std::max_element(excerpt.begin(), excerpt.end()) > 0.4f);
                  for (size_t i = 0; i < excerpt.size(); ++i) {
                        QVERIFY(std::abs(excerpt[i] - mix[start * 2 + i]) < 0.0001f);
                        QCOMPARE(excerpt[i], excerpt[i ^ 1]);
                        }
                  }
            // Muting advances the same decoder used after unmuting.
            track->seek(double(start) / rate, rate);
            excerpt.fill(0.f);
            track->mix(128, excerpt.data(), 1.f, { 0.f, 0.f });
            track->mix(128, excerpt.data() + 256, 1.f, { 0.f, .5f });
            for (int i = 0; i < 256; ++i) {
                  QCOMPARE(excerpt[i], 0.f);
                  const float expected = i % 2 ? (mix[start * 2 + 256 + i] - .1f) * .5f : 0.f;
                  QVERIFY(std::abs(excerpt[256 + i] - expected) < .0001f);
                  }

            track->seek(2, rate);
            excerpt.fill(0.1f);
            track->mix(excerpt.size() / 2, excerpt.data(), 1.0f);
            QVERIFY(std::all_of(excerpt.begin(), excerpt.end(), [](float v) { return v == 0.1f; }));
            }

      void specialPlayMix()
            {
            Audio audio;
            Channel channel;
            for (bool mute : { false, true }) {
                  for (bool solo : { false, true }) {
                        for (bool instrumentSolo : { false, true }) {
                              const AudioMix mix { 50, 127, mute, solo };
                              audio.setMix(mix);
                              audio.setSoloMute(instrumentSolo && !solo);
                              const auto mode = mix.specialPlayOverride(instrumentSolo);
                              const bool recording = mute || instrumentSolo;
                              QCOMPARE(mode, recording ? AudioTrackOverride::Solo : AudioTrackOverride::Mute);
                              QCOMPARE(audio.gains(mode)[0], 0.f);
                              QCOMPARE(audio.gains(mode)[1], recording ? .5f : 0.f);
                              QVERIFY(audio.mix() == mix);
                              QCOMPARE(audio.gains()[1], mute || (instrumentSolo && !solo) ? 0.f : .5f);

                              channel.setSolo(false);
                              channel.setSoloMute(instrumentSolo, solo);
                              QCOMPARE(channel.mutedForPlayback(mode), recording);
                              QCOMPARE(channel.soloMute(), instrumentSolo || solo);
                              }
                        }
                  }
            channel.setSolo(true);
            channel.setSoloMute(false);
            QVERIFY(!channel.mutedForPlayback(AudioTrackOverride::Solo));
            channel.setMute(true);
            QVERIFY(channel.mutedForPlayback(AudioTrackOverride::Solo));
            channel.setMute(false);
            // Channels outside the playback excerpt stay silent in either mix.
            channel.setSoloMute(true);
            QVERIFY(channel.mutedForPlayback(AudioTrackOverride::Solo));
            QVERIFY(channel.mutedForPlayback(AudioTrackOverride::Mute));
            }

      void readLegacyTrack_data()
            {
            QTest::addColumn<bool>("compressed");
            QTest::addColumn<int>("mode");
            QTest::newRow("archived score and audio") << true << int(PlayMode::SYNTHESIZER_AND_AUDIO);
            QTest::newRow("archived audio only") << true << int(PlayMode::AUDIO);
            QTest::newRow("inline score only") << false << int(PlayMode::SYNTHESIZER);
            }

      void readLegacyTrack()
            {
            QFETCH(bool, compressed);
            QFETCH(int, mode);
            QFile file(root + "/test.mscx");
            QVERIFY(file.open(QIODevice::ReadOnly));
            QByteArray notation = file.readAll();
            QByteArray audio = "<Audio><path>legacy.ogg</path><pan>19</pan>";
            if (!compressed)
                  audio += "<data>" + recording.toBase64() + "</data>";
            audio += "</Audio>";
            const QByteArray source = "<playMode>" + QByteArray::number(mode) + "</playMode>";
            notation.replace("<Score>", "<Score>" + (compressed ? source + audio : audio + source));

            QBuffer input;
            if (compressed) {
                  QVERIFY(input.open(QIODevice::WriteOnly));
                  MQZipWriter zip(&input);
                  zip.addFile("META-INF/container.xml", "<container><rootfiles><rootfile full-path=\"score.mscx\"/></rootfiles></container>");
                  zip.addFile("score.mscx", notation);
                  zip.addFile("audio.ogg", recording);
                  zip.close();
                  }
            else
                  input.setData(notation);

            QVERIFY(input.open(QIODevice::ReadOnly));
            MasterScore score(mscore->baseStyle());
            QCOMPARE(score.loadMsc(compressed ? "old.mscz" : "old.mscx", &input, false), Score::FileError::FILE_NO_ERROR);
            QVERIFY(score.audio());
            QCOMPARE(score.audio()->data(), recording);
            QCOMPARE(score.audio()->path(), QString("legacy.ogg"));
            QCOMPARE(int(score.audio()->mix().pan), 19);
            QCOMPARE(int(score.playMode()), mode);
            }

      void saveAndUndo()
            {
            std::unique_ptr<MasterScore> original(readScore("test.mscx"));
            QVERIFY(original);
            auto audio = std::make_shared<Audio>();
            audio->setPath("pulse.ogg");
            audio->setData(recording);
            original->startCmd();
            original->undo(new ChangeAudio(original.get(), audio, PlayMode::SYNTHESIZER_AND_AUDIO));
            original->endCmd();
            QVERIFY(original->dirty());
            original->undoRedo(true, nullptr);
            QVERIFY(!original->audio());
            original->undoRedo(false, nullptr);
            QCOMPARE(original->audio(), audio.get());

            QCOMPARE(audio->gains()[0], 1.f);
            QCOMPARE(audio->gains()[1], 1.f);
            QVERIFY(!original->midiMapping().empty());
            Channel* instrument = original->midiMapping().front().articulation();
            instrument->setSolo(true);
            original->updateSoloMute();
            QCOMPARE(audio->gains()[0], 0.f);
            instrument->setSolo(false);
            original->updateSoloMute();

            AudioMix mix;
            mix.volume = 50;
            mix.pan = 0;
            mix.solo = true;
            original->startCmd();
            audio->undoChangeMix(original.get(), mix);
            original->endCmd();
            QVERIFY(instrument->soloMute());
            QCOMPARE(audio->gains()[0], .5f);
            QCOMPARE(audio->gains()[1], 0.f);
            original->undoRedo(true, nullptr);
            QVERIFY(audio->mix() == AudioMix{});
            QVERIFY(!instrument->soloMute());
            original->undoRedo(false, nullptr);
            QVERIFY(audio->mix() == mix);
            QVERIFY(instrument->soloMute());

            original->startCmd();
            original->undo(new ChangeAudio(original.get(), PlayMode::SYNTHESIZER));
            original->endCmd();
            QVERIFY(!instrument->soloMute());
            original->undoRedo(true, nullptr);
            QVERIFY(instrument->soloMute());
            mix.mute = true;
            original->startCmd();
            audio->undoChangeMix(original.get(), mix);
            original->endCmd();
            QCOMPARE(audio->gains()[0], 0.f);

            for (bool compressed : { false, true }) {
                  QBuffer buffer;
                  QVERIFY(buffer.open(QIODevice::ReadWrite));
                  const QString name = compressed ? "test.mscz" : "test.mscx";
                  if (compressed)
                        QVERIFY(original->saveCompressedFile(&buffer, "test.mscx", false, false));
                  else
                        QVERIFY(original->Score::saveFile(&buffer, false));
                  buffer.close();
                  if (compressed) {
                        QVERIFY(buffer.open(QIODevice::ReadOnly));
                        MQZipReader zip(&buffer);
                        const QByteArray notation = zip.fileData("test.mscx");
                        QVERIFY(!notation.isEmpty());
                        QVERIFY(!notation.contains("<Audio"));
                        QVERIFY(!notation.contains("<playMode>"));
                        QVERIFY(zip.fileData("audio.ogg").isEmpty());
                        QCOMPARE(zip.fileData("AudioTrack/recording.ogg"), recording);
                        QVERIFY(zip.fileData("AudioTrack/track.xml").contains("<AudioTrack"));
                        zip.close();

                        // A reader that ignores the private ZIP entries sees a playable score.
                        QBuffer scoreOnly;
                        scoreOnly.setData(notation);
                        QVERIFY(scoreOnly.open(QIODevice::ReadOnly));
                        MasterScore plain(original->style());
                        QCOMPARE(plain.loadMsc("score.mscx", &scoreOnly, false), Score::FileError::FILE_NO_ERROR);
                        QVERIFY(!plain.audio());
                        QCOMPARE(plain.playMode(), PlayMode::SYNTHESIZER);
                        QVERIFY(!plain.midiMapping().front().articulation()->soloMute());
                        }
                  else {
                        QVERIFY(buffer.data().contains("<AudioTrack"));
                        QVERIFY(!buffer.data().contains("<Audio>"));
                        QVERIFY(!buffer.data().contains("<playMode>"));
                        }

                  QVERIFY(buffer.open(QIODevice::ReadOnly));
                  MasterScore restored(original->style());
                  QCOMPARE(restored.loadMsc(name, &buffer, false), Score::FileError::FILE_NO_ERROR);
                  QVERIFY(restored.audio());
                  QCOMPARE(restored.playMode(), PlayMode::SYNTHESIZER_AND_AUDIO);
                  QCOMPARE(restored.audio()->data(), recording);
                  QCOMPARE(restored.audio()->path(), QString("pulse.ogg"));
                  QVERIFY(restored.audio()->mix() == mix);
                  QVERIFY(restored.midiMapping().front().articulation()->soloMute());
                  }
            }
      };

QTEST_MAIN(TestAudioTrack)
#include "tst_audiotrack.moc"
