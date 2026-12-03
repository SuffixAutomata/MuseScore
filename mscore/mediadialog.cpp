//=============================================================================
//  MuseScore
//  Linux Music Score Editor
//
//  Copyright (C) 20011 Werner Schweer and others
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU General Public License version 2.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
//=============================================================================

#include "mediadialog.h"
#include "icons.h"
#include "audiotrack.h"
#include "musescore.h"
#include "libmscore/score.h"
#include "libmscore/audio.h"
#include "scoreview.h"
#include "omr/omr.h"
#include "libmscore/undo.h"

namespace Ms {

//---------------------------------------------------------
//   MediaDialog
//---------------------------------------------------------

MediaDialog::MediaDialog(QWidget* parent)
   : QDialog(parent)
      {
      setObjectName("MediaDialog");
      setupUi(this);
      setWindowFlags(this->windowFlags() & ~Qt::WindowContextHelpButtonHint);
#ifdef OMR
      scanGroup->setVisible(enableExperimental);
#else
      scanGroup->hide();
#endif

      connect(addScan,         SIGNAL(clicked()), SLOT(addScanPressed()));
      connect(removeScan,      SIGNAL(clicked()), SLOT(removeScanPressed()));
      connect(addAudio,        SIGNAL(clicked()), SLOT(addAudioPressed()));
      connect(removeAudio,     SIGNAL(clicked()), SLOT(removeAudioPressed()));
      connect(scanFileButton,  SIGNAL(clicked()), SLOT(scanFileButtonPressed()));

      scanFileButton->setIcon(*icons[int(Icons::fileOpen_ICON)]);

      MuseScore::restoreGeometry(this);
      }

//---------------------------------------------------------
//   setScore
//---------------------------------------------------------

void MediaDialog::setScore(Score* s)
      {
      score = s->masterScore();
      Omr* omr = score->masterScore()->omr();
      if (omr) {
            scanFile->setText(omr->path());
            addScan->setEnabled(false);
            removeScan->setEnabled(true);
            scanFileButton->setEnabled(false);
            }
      else {
            scanFile->setText(QString());
            addScan->setEnabled(true);
            removeScan->setEnabled(false);
            scanFileButton->setEnabled(true);
            }
      const Audio* audio = score->audio();
      audioFile->setText(audio ? QFileInfo(audio->path()).fileName() : QString());
      addAudio->setEnabled(!audio && !score->readOnly());
      removeAudio->setEnabled(audio && !score->readOnly());
      }

//---------------------------------------------------------
//   addScanPressed
//---------------------------------------------------------

void MediaDialog::addScanPressed()
      {
      QString path = scanFile->text();
      if (score->masterScore()->omr() || path.isEmpty())
            return;
      Omr* omr = new Omr(path, score);
      if (!omr->readPdf()) {
            qDebug("read omr failed");
            delete omr;
            return;
            }
      score->masterScore()->setOmr(omr);
      mscore->currentScoreView()->showOmr(true);
      }

//---------------------------------------------------------
//   removeScanPressed
//---------------------------------------------------------

void MediaDialog::removeScanPressed()
      {
      mscore->currentScoreView()->showOmr(false);
      score->removeOmr();
      scanFile->setText(QString());
      addScan->setEnabled(true);
      removeScan->setEnabled(false);
      scanFileButton->setEnabled(true);
      }

//---------------------------------------------------------
//   addAudioPressed
//---------------------------------------------------------

void MediaDialog::addAudioPressed()
      {
      const QString path = mscore->getAudioFile(QString());
      if (path.isEmpty())
            return;
      QFile file(path);
      const bool opened = file.open(QIODevice::ReadOnly);
      const QByteArray data = opened ? file.readAll() : QByteArray();
      if (!opened || file.error() != QFile::NoError) {
            QMessageBox::warning(this, tr("Add Audio Track"), file.errorString());
            return;
            }
      if (!AudioTrack::open(data)) {
            QMessageBox::warning(this, tr("Add Audio Track"), tr("Choose a mono or stereo Ogg Vorbis recording."));
            return;
            }
      auto audio = std::make_shared<Audio>();
      audio->setPath(QFileInfo(path).fileName());
      audio->setData(data);
      score->startCmd();
      score->undo(new ChangeAudio(score, audio, PlayMode::SYNTHESIZER_AND_AUDIO));
      score->endCmd();
      setScore(score);
      }

void MediaDialog::removeAudioPressed()
      {
      score->startCmd();
      score->undo(new ChangeAudio(score, nullptr, PlayMode::SYNTHESIZER));
      score->endCmd();
      setScore(score);
      }

//---------------------------------------------------------
//   scanFileButtonPressed
//---------------------------------------------------------

void MediaDialog::scanFileButtonPressed()
      {
      QString s = mscore->getScanFile(QString());
      if (!s.isNull())
            scanFile->setText(s);
      }

//---------------------------------------------------------
//   hideEvent
//---------------------------------------------------------

void MediaDialog::hideEvent(QHideEvent* event)
      {
      MuseScore::saveGeometry(this);
      QWidget::hideEvent(event);
      }

}

