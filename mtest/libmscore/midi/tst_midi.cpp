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

#include <QCoreApplication>
#include <QFile>
#include <QIODevice>
#include <QTextStream>
#include <QtTest/QtTest>

#include "audio/exports/exportmidi.h"
#include "audio/midi/fluid/fluid.h"
#include "audio/midi/msynthesizer.h"
#include "mscore/playbackpreroll.h"

#include "libmscore/chord.h"
#include "libmscore/durationtype.h"
#include "libmscore/keysig.h"
#include "libmscore/mcursor.h"
#include "libmscore/measure.h"
#include "libmscore/mscore.h"
#include "libmscore/note.h"
#include "libmscore/pedal.h"
#include "libmscore/rendermidi.h"
#include "libmscore/score.h"
#include "libmscore/segment.h"

#include "mtest/testutils.h"
#define DIR QString("libmscore/midi/")

#define endl Qt::endl
#define dec Qt::dec

namespace Ms {
      extern Score::FileError importMidi(MasterScore*, const QString&);
      }

using namespace Ms;

//---------------------------------------------------------
//   TestMidi
//---------------------------------------------------------

class TestMidi : public QObject, public MTest
      {
      Q_OBJECT
      void midiExportTestRef(const QString& file);
      void testMidiExport(MasterScore* score, const QString& writeFile, const QString& refFile);

      void testTimeStretchFermata(MasterScore* score, const QString& file, const QString& testName);
      void testTimeStretchFermataTempoEdit(MasterScore* score, const QString& file, const QString& testName);

   private slots:
      void initTestCase();
      void midi01();
      void midi02();
      void midi03();
      void events_data();
      void events();
      void midiBendsExport1() { midiExportTestRef("testBends1"); }
      void midiBendsExport2() { midiExportTestRef("testBends2"); }      // Play property test
      void midiPortExport()   { midiExportTestRef("testMidiPort"); }
      void midiArpeggio()     { midiExportTestRef("testArpeggio"); }
      void midiMutedUnison()  { midiExportTestRef("testMutedUnison"); }
      void midi184376ExportMidiInitialKeySig()
            {
            midiExportTestRef("testInitialKeySigThenRepeatToMeas2");    // tick 0 has Bb keysig.  Meas 2 has no key sig. Meas 2 repeats back to start of Meas 2.  Result should have initial Bb keysig
            midiExportTestRef("testRepeatsWithKeySigs");                // 5 measures, with a key sig on every measure. Meas 3-4 are repeated.
            midiExportTestRef("testRepeatsWithKeySigsExceptFirstMeas"); // 5 measures, with a key sig on every measure except meas 0.  Meas 3-4 are repeated.
            }
      void midiVolta()
          {
          midiExportTestRef("testVoltaTemp"); // test changing temp in prima and seconda volta
          midiExportTestRef("testVoltaDynamic"); // test changing Dynamic in prima and seconda volta
          midiExportTestRef("testVoltaStaffText"); // test changing StaffText in prima and seconda volta
          }
      void midiTimeStretchFermata();
      void midiTimeStretchFermataContinuousView();
      void midiTimeStretchFermataTempoEdit();
      void midiTimeStretchFermataTempoEditContinuousView();
      void midiSingleNoteDynamics();
      void sustainOnSeekAfterEdit();
      void playbackPreRoll();
      };

//---------------------------------------------------------
//   initTestCase
//---------------------------------------------------------

void TestMidi::initTestCase()
      {
      initMTest();
      }


void TestMidi::events_data()
      {
      QTest::addColumn<QString>("file");
      // Test Metronome
      QTest::newRow("testMetronomeSimple") <<  "testMetronomeSimple";
      QTest::newRow("testMetronomeCompound") <<  "testMetronomeCompound";
      QTest::newRow("testMetronomeAnacrusis") <<  "testMetronomeAnacrusis";
      // Test Eighth Swing
      QTest::newRow("testSwing8thSimple") <<  "testSwing8thSimple";
      QTest::newRow("testSwing8thTies") <<  "testSwing8thTies";
      QTest::newRow("testSwing8thTriplets") <<  "testSwing8thTriplets";
      QTest::newRow("testSwing8thDots") <<  "testSwing8thDots";
      // Test Sixteenth Swing
      QTest::newRow("testSwing16thSimple") <<  "testSwing16thSimple";
      QTest::newRow("testSwing16thTies") <<  "testSwing16thTies";
      QTest::newRow("testSwing16thTriplets") <<  "testSwing16thTriplets";
      QTest::newRow("testSwing16thDots") <<  "testSwing16thDots";
      QTest::newRow("testSwingOdd") <<  "testSwingOdd";
      QTest::newRow("testSwingPickup") <<  "testSwingPickup";
      // Test Text Cominations
      QTest::newRow("testSwingStyleText") <<  "testSwingStyleText";
//TODO::ws      QTest::newRow("testSwingTexts") <<  "testSwingTexts";
      // ornaments
      QTest::newRow("testMordents") <<  "testMordents";
      //QTest::newRow("testBaroqueOrnaments") << "testBaroqueOrnaments"; // fail, at least a problem with the first note and stretch
      QTest::newRow("testOrnamentAccidentals") << "testOrnamentAccidentals";
//TODO      QTest::newRow("testGraceBefore") <<  "testGraceBefore";
      QTest::newRow("testBeforeAfterGraceTrill") <<  "testBeforeAfterGraceTrill";
      QTest::newRow("testBeforeAfterGraceTrillPlay=false") <<  "testBeforeAfterGraceTrillPlay=false";
      QTest::newRow("testKantataBWV140Excerpts") <<  "testKantataBWV140Excerpts";
      QTest::newRow("testTrillTransposingInstrument") <<  "testTrillTransposingInstrument";
      QTest::newRow("testAndanteExcerpts") <<  "testAndanteExcerpts";
      QTest::newRow("testTrillLines") << "testTrillLines";
      QTest::newRow("testTrillTempos") << "testTrillTempos";
//      QTest::newRow("testTrillCrossStaff") << "testTrillCrossStaff";
      QTest::newRow("testOrnaments") << "testOrnaments";
      QTest::newRow("testOrnamentsTrillsOttava") << "testOrnamentsTrillsOttava";
      QTest::newRow("testTieTrill") << "testTieTrill";
      // glissando
      QTest::newRow("testGlissando") << "testGlissando";
      QTest::newRow("testGlissandoAcrossStaffs") << "testGlissandoAcrossStaffs";
      QTest::newRow("testGlissando-71826") << "testGlissando-71826";
      // pedal
//      QTest::newRow("testPedal") <<  "testPedal";
      // multi note tremolo
      QTest::newRow("testMultiNoteTremolo") << "testMultiNoteTremolo";
      QTest::newRow("testMultiNoteTremoloTuplet") << "testMultiNoteTremoloTuplet";
      // Test Pauses
      QTest::newRow("testPauses") <<  "testPauses";
      QTest::newRow("testPausesRepeats") <<  "testPausesRepeats";
      QTest::newRow("testPausesTempoTimesigChange") <<  "testPausesTempoTimesigChange";
      QTest::newRow("testGuitarTrem") <<  "testGuitarTrem";
      QTest::newRow("testPlayArticulation") << "testPlayArticulation";
      QTest::newRow("testTremoloDynamics") << "testTremoloDynamics";
      QTest::newRow("testRepeatsDynamics") << "testRepeatsDynamics";
      QTest::newRow("testArticulationDynamics") << "testArticulationDynamics";
      QTest::newRow("testChannelsDynamics") << "testChannelsDynamics";
      }

//---------------------------------------------------------
//   saveMidi
//---------------------------------------------------------

bool saveMidi(Score* score, const QString& name)
      {
      ExportMidi em(score);
      return em.write(name, true, true);
      }


//---------------------------------------------------------
//   compareElements
//---------------------------------------------------------

bool compareElements(Element* e1, Element* e2)
      {
      if (e1->type() != e2->type())
            return false;
      if (e1->type() == ElementType::TIMESIG) {
            }
      else if (e1->type() == ElementType::KEYSIG) {
            KeySig* ks1 = static_cast<KeySig*>(e1);
            KeySig* ks2 = static_cast<KeySig*>(e2);
            if (ks1->key() != ks2->key()) {
                  qDebug("      key signature %d  !=  %d", int(ks1->key()), int(ks2->key()));
                  return false;
                  }
            }
      else if (e1->type() == ElementType::CLEF) {
            }
      else if (e1->type() == ElementType::REST) {
            }
      else if (e1->type() == ElementType::CHORD) {
            Ms::Chord* c1 = static_cast<Ms::Chord*>(e1);
            Ms::Chord* c2 = static_cast<Ms::Chord*>(e2);
            if (c1->ticks() != c2->ticks()) {
                  Fraction f1 = c1->ticks();
                  Fraction f2 = c2->ticks();
                  qDebug("      chord duration %d/%d  !=  %d/%d",
                     f1.numerator(), f1.denominator(),
                     f2.numerator(), f2.denominator()
                     );
                  return false;
                  }
            if (c1->notes().size() != c2->notes().size()) {
                  qDebug("      != note count");
                  return false;
                  }
            int n = c1->notes().size();
            for (int i = 0; i < n; ++i) {
                  Note* n1 = c1->notes()[i];
                  Note* n2 = c2->notes()[i];
                  if (n1->pitch() != n2->pitch()) {
                        qDebug("      != pitch note %d", i);
                        return false;
                        }
                  if (n1->tpc() != n2->tpc()) {
                        qDebug("      note tcp %d != %d", n1->tpc(), n2->tpc());
                        // return false;
                        }
                  }
            }

      return true;
      }

//---------------------------------------------------------
//   compareScores
//---------------------------------------------------------

bool compareScores(Score* score1, Score* score2)
      {
      int staves = score1->nstaves();
      if (score2->nstaves() != staves) {
            printf("   stave count different %d %d\n", staves, score2->nstaves());
            return false;
            }
      Segment* s1 = score1->firstMeasure()->first();
      Segment* s2 = score2->firstMeasure()->first();

      int tracks = staves * VOICES;
      for (;;) {
            for (int track = 0; track < tracks; ++track) {
                  Element* e1 = s1->element(track);
                  Element* e2 = s2->element(track);
                  if ((e1 && !e2) || (e2 && !e1)) {
                        printf("   elements different\n");
                        return false;
                        }
                  if (e1 == 0)
                        continue;
                  if (!compareElements(e1, e2)) {
                        printf("   %s != %s\n", e1->name(), e2->name());
                        return false;
                        }
                  printf("   ok: %s\n", e1->name());
                  }
            s1 = s1->next1();
            s2 = s2->next1();
            if ((s1 && !s2) || (s2 && !s1)) {
                  printf("   segment count different\n");
                  return false;
                  }
            if (s1 == 0)
                  break;
            }
      return true;
      }

//---------------------------------------------------------
///   midi01
///   write/read midi file with timesig 4/4
//---------------------------------------------------------

void TestMidi::midi01()
      {
      MCursor c;
      c.setTimeSig(Fraction(4,4));
      c.createScore("test1a");
      c.addPart("voice");
      c.move(0, Fraction(0,1));     // move to track 0 tick 0

      c.addKeySig(Key(1));
      c.addTimeSig(Fraction(4,4));
      c.addChord(60, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(61, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(62, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(63, TDuration(TDuration::DurationType::V_QUARTER));
      MasterScore* score = c.score();

      score->doLayout();
      score->rebuildMidiMapping();
      c.saveScore();
      saveMidi(score, "test1.mid");

      MasterScore* score2 = new MasterScore(mscore->baseStyle());
      score2->setName("test1b");
      QCOMPARE(importMidi(score2, "test1.mid"), Score::FileError::FILE_NO_ERROR);

      score2->doLayout();
      score2->rebuildMidiMapping();
      MCursor c2(score2);
      c2.saveScore();

      QVERIFY(compareScores(score, score2));

      delete score;
      delete score2;
      }

//---------------------------------------------------------
///   midi02
///   write/read midi file with timesig 3/4
//---------------------------------------------------------

void TestMidi::midi02()
      {
      MCursor c;
      c.setTimeSig(Fraction(3,4));
      c.createScore("test2a");
      c.addPart("voice");
      c.move(0, Fraction(0,1));     // move to track 0 tick 0

      c.addKeySig(Key(2));
      c.addTimeSig(Fraction(3,4));
      c.addChord(60, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(61, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(62, TDuration(TDuration::DurationType::V_QUARTER));
      MasterScore* score = c.score();

      score->doLayout();
      score->rebuildMidiMapping();
      c.saveScore();
      saveMidi(score, "test2.mid");

      MasterScore* score2 = new MasterScore(mscore->baseStyle());
      score2->setName("test2b");

      QCOMPARE(importMidi(score2, "test2.mid"), Score::FileError::FILE_NO_ERROR);

      score2->doLayout();
      score2->rebuildMidiMapping();
      MCursor c2(score2);
      c2.saveScore();

      QVERIFY(compareScores(score, score2));

      delete score;
      delete score2;
      }

//---------------------------------------------------------
///   midi03
///   write/read midi file with key sig
//---------------------------------------------------------

void TestMidi::midi03()
      {
      MCursor c;
      c.setTimeSig(Fraction(4,4));
      c.createScore("test3a");
      c.addPart("voice");
      c.move(0, Fraction(0,1));     // move to track 0 tick 0

      c.addKeySig(Key(1));
      c.addTimeSig(Fraction(4,4));
      c.addChord(60, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(61, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(62, TDuration(TDuration::DurationType::V_QUARTER));
      c.addChord(63, TDuration(TDuration::DurationType::V_QUARTER));
      MasterScore* score = c.score();

      score->doLayout();
      score->rebuildMidiMapping();
      c.saveScore();
      saveMidi(score, "test3.mid");

      MasterScore* score2 = new MasterScore(mscore->baseStyle());
      score2->setName("test3b");
      QCOMPARE(importMidi(score2, "test3.mid"), Score::FileError::FILE_NO_ERROR);

      score2->doLayout();
      score2->rebuildMidiMapping();
      MCursor c2(score2);
      c2.saveScore();

      QVERIFY(compareScores(score, score2));

      delete score;
      delete score2;
      }

//---------------------------------------------------------
//   testTimeStretchFermata
//---------------------------------------------------------

void TestMidi::testTimeStretchFermata(MasterScore* score, const QString& file, const QString& testName)
      {
      const QString writeFile = QString("%1-%2-test-%3.mid").arg(file).arg(testName);
      const QString reference(DIR + file + "-ref.mid");

      testMidiExport(score, writeFile.arg(1), reference);

      const Fraction frac1 = 2 * Fraction(4, 4) + Fraction(2, 4); // 3rd measure, 3rd beat
      score->doLayoutRange(frac1, frac1);
      testMidiExport(score, writeFile.arg(2), reference);

      const Fraction frac2 = 6 * Fraction(4, 4); // 7th measure
      score->doLayoutRange(frac2, frac2);
      testMidiExport(score, writeFile.arg(3), reference);
      }

//---------------------------------------------------------
//   midiTimeStretchFermata
//---------------------------------------------------------

void TestMidi::midiTimeStretchFermata()
      {
      const QString file("testTimeStretchFermata");
      const QString readFile(DIR + file + ".mscx");

      MasterScore* score = readScore(readFile);

      testTimeStretchFermata(score, file, "page");

      delete score;
      }

//---------------------------------------------------------
//   midiTimeStretchFermataContinuousView
///   Checks continuous view tempo issues like #289922.
//---------------------------------------------------------

void TestMidi::midiTimeStretchFermataContinuousView()
      {
      const QString file("testTimeStretchFermata");
      const QString readFile(DIR + file + ".mscx");

      MasterScore* score = readScore(readFile);
      score->setLayoutMode(LayoutMode::LINE);
      score->doLayout();

      testTimeStretchFermata(score, file, "linear");

      delete score;
      }

//---------------------------------------------------------
//   testTimeStretchFermataTempoEdit
///   see the issue #290997
//---------------------------------------------------------

void TestMidi::testTimeStretchFermataTempoEdit(MasterScore* score, const QString& file, const QString& testName)
      {
      const QString writeFile = QString("%1-%2-test-%3.mid").arg(file).arg(testName);
      const QString reference(DIR + file + "-%1-ref.mid");

      Element* tempo = score->firstSegment(SegmentType::ChordRest)->findAnnotation(ElementType::TEMPO_TEXT, -1, 3);
      Q_ASSERT(tempo && tempo->isTempoText());

      const int scoreTempo = 200;
      const int defaultTempo = 120;
      const qreal defaultTempoBps = defaultTempo / 60.0;

      testMidiExport(score, writeFile.arg("init"), reference.arg(scoreTempo));

      score->startCmd();
      tempo->undoChangeProperty(Pid::TEMPO_FOLLOW_TEXT, false, PropertyFlags::UNSTYLED);
      tempo->undoChangeProperty(Pid::TEMPO, defaultTempoBps, PropertyFlags::UNSTYLED);
      score->endCmd();
      testMidiExport(score, writeFile.arg("change-tempo"), reference.arg(defaultTempo));

      // undo the last changes
      score->startCmd();
      score->undoRedo(/* undo */ true, /* EditData */ nullptr);
      score->endCmd();
      testMidiExport(score, writeFile.arg("undo-change-tempo"), reference.arg(scoreTempo));

      score->startCmd();
      score->undoRemoveElement(tempo);
      score->endCmd();
      testMidiExport(score, writeFile.arg("remove-tempo"), reference.arg(defaultTempo));

      // undo the last changes
      score->startCmd();
      score->undoRedo(/* undo */ true, /* EditData */ nullptr);
      score->endCmd();
      testMidiExport(score, writeFile.arg("undo-remove-tempo"), reference.arg(scoreTempo));
      }

//---------------------------------------------------------
//   midiTimeStretchFermataTempoEdit
//---------------------------------------------------------

void TestMidi::midiTimeStretchFermataTempoEdit()
      {
      const QString file("testTimeStretchFermataTempoEdit");
      const QString readFile(DIR + file + ".mscx");

      MasterScore* score = readScore(readFile);

      testTimeStretchFermataTempoEdit(score, file, "page");

      delete score;
      }

//---------------------------------------------------------
//   midiTimeStretchFermataTempoEditContinuousView
//---------------------------------------------------------

void TestMidi::midiTimeStretchFermataTempoEditContinuousView()
      {
      const QString file("testTimeStretchFermataTempoEdit");
      const QString readFile(DIR + file + ".mscx");

      MasterScore* score = readScore(readFile);
      score->setLayoutMode(LayoutMode::LINE);
      score->doLayout();

      testTimeStretchFermataTempoEdit(score, file, "linear");

      delete score;
      }

//---------------------------------------------------------
//   midiSingleNoteDynamics
//---------------------------------------------------------

void TestMidi::midiSingleNoteDynamics()
      {
      const QString file("testSingleNoteDynamics");
      QString readFile(DIR   + file + ".mscx");
      QString writeFile(file + "-test.mid");
      QString reference(DIR + file + "-ref.mid");

      MasterScore* score = readScore(readFile);
      score->doLayout();
      testMidiExport(score, writeFile, reference);

      delete score;
      }

//---------------------------------------------------------
//   playbackPreRoll
//---------------------------------------------------------

void TestMidi::playbackPreRoll()
      {
      std::unique_ptr<MasterScore> score(readScore(DIR + "testMetronomeSimple.mscx"));
      QVERIFY(score);
      MidiRenderer midi(score.get());
      midi.getChunkAt(0);
      MasterSynthesizer synth;
      synth.setSampleRate(MScore::sampleRate);
      auto fluid = new FluidS::Fluid;
      fluid->init(MScore::sampleRate);
      synth.registerSynthesizer(fluid);
      QVERIFY(fluid->addSoundFont(root + "/../share/sound/FluidR3Mono_GM.sf3"));
      for (const auto& e : score->midiMapping(0)->articulation()->initList()) {
            if (e.type() != ME_INVALID)
                  synth.play(NPlayEvent(e), 0);
            }

      // Compare a held key and a released, pedaled key to continuous audio.
      // A loud attack exactly on the cursor belongs to ordinary playback.
      const int target = DIVISION * 2;
      EventMap events;
      events.emplace(0, NPlayEvent(ME_NOTEON, 0, 48, 90));
      events.emplace(0, NPlayEvent(ME_NOTEON, 0, 64, 80));
      events.emplace(1, NPlayEvent(ME_CONTROLLER, 0, CTRL_SUSTAIN, 127));
      events.emplace(DIVISION, NPlayEvent(ME_NOTEON, 0, 48, 0));
      events.emplace(target, NPlayEvent(ME_NOTEON, 0, 88, 127));

      int frame = 0;
      for (const auto& entry : events) {
            const int next = int(score->utick2utime(entry.first) * MScore::sampleRate);
            while (frame < next) {
                  float discard[256] {};
                  const int frames = std::min(128, next - frame);
                  synth.process(frames, discard);
                  frame += frames;
                  }
            if (entry.first != target)
                  synth.play(entry.second, 0);
            }
      float expected[256] {};
      // Split the first 16 frames across two callbacks.
      auto renderStart = [&](float* buffer) {
            synth.process(5, buffer);
            synth.process(123, buffer + 10);
            };
      renderStart(expected);

      PlaybackPreRoll preRoll;
      QVERIFY(preRoll.prepare(*score, midi, events, synth, target));
      synth.allSoundsOff(-1);
      const NPlayEvent audition(ME_NOTEON, 0, 77, 95);
      float preview[1024] {}, previewDuringPrediction[1024] {};
      synth.play(audition, 0);
      synth.process(256, preview);
      synth.process(256, preview + 512);
      synth.allSoundsOff(-1);
      synth.play(audition, 0);
      synth.process(256, previewDuringPrediction);

      // A zero budget forces a yield after each operation. An early Play
      // cannot take a partial voice, and an idle callback cannot leak it.
      int slices = 0;
      while (!preRoll.render(0)) {
            QVERIFY(!preRoll.activate());
            QVERIFY(++slices < 2000);
            }
      QVERIFY(slices > 1);
      synth.process(256, previewDuringPrediction + 512);
      QVERIFY(std::equal(std::begin(preview), std::end(preview), std::begin(previewDuringPrediction)));
      synth.allSoundsOff(-1);
      float idle[256] {};
      synth.process(128, idle);
      QVERIFY(std::all_of(std::begin(idle), std::end(idle), [](float v) { return v == 0; }));
      QVERIFY(preRoll.activate());
      QVERIFY(!preRoll.activate());
      float actual[256] {};
      renderStart(actual);
      QVERIFY(actual[0] == 0.0f && actual[1] == 0.0f);
      double energy = 0;
      double error = 0;
      for (int i = 0; i < 256; ++i) {
            const float t = std::min(i / 2, 15) / 15.0f;
            const float faded = expected[i] * (t * t * (3.0f - 2.0f * t));
            energy += faded * faded;
            error += (actual[i] - faded) * (actual[i] - faded);
            }
      QVERIFY(energy > 0.000001);
      QVERIFY(error < energy * 0.00001);

      const int later = 6 * DIVISION;
      const int first = PlaybackPreRoll::firstUtick(*score, later);
      QVERIFY(first > 0);
      events.clear();
      events.emplace(first - 1, NPlayEvent(ME_NOTEON, 0, 60, 90));
      events.emplace(later, NPlayEvent(ME_NOTEON, 0, 62, 90));
      QVERIFY(!preRoll.prepare(*score, midi, events, synth, later));

      // A chord that exceeds the attack budget must never be partly audible.
      for (int pitch = 30; pitch < 79; ++pitch)
            events.emplace(first + 1, NPlayEvent(ME_NOTEON, 0, pitch, 90));
      QVERIFY(!preRoll.prepare(*score, midi, events, synth, later));
      events.emplace(later - 1, NPlayEvent(ME_NOTEON, 0, 86, 90));
      QVERIFY(preRoll.prepare(*score, midi, events, synth, later));

      // Even below 48 attacks, an old sustained chord can exhaust the time
      // budget. Keep the recent note at its correct age in that case.
      events.clear();
      events.emplace(later - DIVISION / 4, NPlayEvent(ME_NOTEON, 0, 72, 90));
      auto renderCarry = [&](float* audio) {
            QVERIFY(preRoll.prepare(*score, midi, events, synth, later));
            while (!preRoll.render(256)) {}
            QVERIFY(preRoll.activate());
            synth.process(128, audio);
            };
      float recent[256] {}, dense[256] {};
      renderCarry(recent);
      for (int pitch = 36; pitch < 52; ++pitch)
            events.emplace(first + 1, NPlayEvent(ME_NOTEON, 0, pitch, 90));
      renderCarry(dense);
      QVERIFY(std::any_of(std::begin(recent), std::end(recent), [](float v) { return v != 0; }));
      QVERIFY(std::equal(std::begin(recent), std::end(recent), std::begin(dense)));

      QVERIFY(preRoll.prepare(*score, midi, events, synth, later));
      while (!preRoll.render(256)) {}
      QVERIFY(preRoll.isReady());
      QVERIFY(fluid->removeSoundFont("FluidR3Mono_GM.sf3"));
      QVERIFY(!preRoll.activate());
      }

//---------------------------------------------------------
//   sustainOnSeekAfterEdit
//---------------------------------------------------------

void TestMidi::sustainOnSeekAfterEdit()
      {
      MCursor cursor;
      cursor.setTimeSig(Fraction(4, 4));
      cursor.createScore("sustainOnSeekAfterEdit");
      cursor.addPart("piano");
      cursor.addTimeSig(Fraction(4, 4));
      const TDuration whole(TDuration::DurationType::V_WHOLE);
      cursor.addChord(60, whole);
      Chord* middle = cursor.addChord(62, whole);
      cursor.addChord(64, whole);
      std::unique_ptr<MasterScore> score(cursor.score());
      auto pedal = new Pedal(score.get());
      pedal->setTrack(0);
      pedal->setTick(Fraction(0, 1));
      pedal->setTick2(Fraction(2, 1));
      score->addSpanner(pedal);
      score->rebuildMidiMapping();

      SynthesizerState synth;
      MidiRenderer renderer(score.get());
      renderer.setMinChunkSize(1);
      EventMap events;
      const int target = middle->tick().ticks() + DIVISION;
      renderer.renderChunk(renderer.getChunkAt(0), &events, synth);
      QCOMPARE(int(renderer.sustainBefore(target, events)[0]), 127);

      // Restart with only the middle measure rendered, as after an edit.
      middle->upNote()->setPitch(63);
      renderer.setScoreChanged();
      events.clear();
      renderer.renderChunk(renderer.getChunkAt(target), &events, synth);
      for (const auto& entry : events)
            QVERIFY(entry.second.type() != ME_CONTROLLER || entry.second.controller() != CTRL_SUSTAIN);
      QCOMPARE(int(renderer.sustainBefore(0, events)[0]), 0);
      QCOMPARE(int(renderer.sustainBefore(target, events)[0]), 127);
      QCOMPARE(int(renderer.sustainBefore(target, events)[1]), 0);

      // The release plays at its own tick. A later seek must start pedal-up.
      const int release = pedal->tick2().ticks() + 2 - MScore::pedalEventsMinTicks;
      QCOMPARE(int(renderer.sustainBefore(release, events)[0]), 127);
      QCOMPARE(int(renderer.sustainBefore(release + 1, events)[0]), 0);

      events.emplace(target, NPlayEvent(ME_CONTROLLER, 0, CTRL_SUSTAIN, 0));
      QCOMPARE(int(renderer.sustainBefore(target, events)[0]), 127);
      QCOMPARE(int(renderer.sustainBefore(target + 1, events)[0]), 0);

      pedal->setTick2(middle->tick());
      renderer.setScoreChanged();
      events.clear();
      renderer.renderChunk(renderer.getChunkAt(target), &events, synth);
      QCOMPARE(int(renderer.sustainBefore(target, events)[0]), 0);
      }

//---------------------------------------------------------
//   events
//---------------------------------------------------------

void TestMidi::events()
      {
      QFETCH(QString, file);

      QString readFile(DIR   + file + ".mscx");
      QString writeFile(file + "-test.txt");
      QString reference(DIR + file + "-ref.txt");

      MasterScore* score = readScore(readFile);
      EventMap events;
      // a temporary, uninitialized synth state so we can render the midi - should fall back correctly
      SynthesizerState ss;
      score->renderMidi(&events, ss);
      qDebug() << "Opened score " << readFile;
      QFile filehandler(writeFile);
      filehandler.open(QIODevice::WriteOnly | QIODevice::Text);
      QTextStream out(&filehandler);

      for (auto iter = events.begin(); iter!= events.end(); ++iter){
            if (iter->second.discard())
                  continue;
            out << qSetFieldWidth(5) << "Tick  =  ";
            out << qSetFieldWidth(5) << iter->first;
            out << qSetFieldWidth(5) << "   Type  = ";
            out << qSetFieldWidth(5) << iter->second.type();
            out << qSetFieldWidth(5) << "   Pitch  = ";
            out << qSetFieldWidth(5) << iter->second.dataA();
            out << qSetFieldWidth(5) << "   Velocity  = ";
            out << qSetFieldWidth(5) << iter->second.dataB();
            out << qSetFieldWidth(5) << "   Channel  = ";
            out << qSetFieldWidth(5) << iter->second.channel();
            out << endl;
            }
      filehandler.close();

      QVERIFY(score);
      QVERIFY(compareFiles(writeFile, reference));
     // QVERIFY(saveCompareScore(score, writeFile, reference));

      delete score;
      }

//---------------------------------------------------------
//   testMidiExport
//---------------------------------------------------------

void TestMidi::testMidiExport(MasterScore* score, const QString& writeFile, const QString& refFile)
      {
      Q_ASSERT(writeFile.endsWith(".mid") && refFile.endsWith(".mid"));
      QVERIFY(saveMidi(score, writeFile));
      QVERIFY(compareFiles(writeFile, refFile));
      }

//---------------------------------------------------------
//   midiExportTest
//   read a MuseScore mscx file, write to a MIDI file and verify against reference
//---------------------------------------------------------

void TestMidi::midiExportTestRef(const QString& file)
      {
      MScore::debugMode = true;
      MasterScore* score = readScore(DIR + file + ".mscx");
      QVERIFY(score);
      score->doLayout();
      score->rebuildMidiMapping();
      testMidiExport(score, QString(file) + ".mid", DIR + QString(file) + "-ref.mid");
      delete score;
      }

QTEST_MAIN(TestMidi)

#include "tst_midi.moc"

