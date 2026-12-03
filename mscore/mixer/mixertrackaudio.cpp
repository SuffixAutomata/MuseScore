// SPDX-License-Identifier: GPL-2.0-only

#include "mixertrackaudio.h"
#include "libmscore/audio.h"
#include "libmscore/score.h"
#include "libmscore/undo.h"

namespace Ms {

MixerTrackAudio::MixerTrackAudio(QWidget* parent, MasterScore* score)
   : QWidget(parent), _score(score), _audio(score->audio())
      {
      setupUi(this);
      setObjectName("MixerTrackAudio");
      partLabel->setText(tr("Audio Track"));
      partLabel->setAlignment(Qt::AlignCenter);
      setFixedWidth(qMax(minimumWidth(), partLabel->sizeHint().width() + 12));
      const QString name = _audio->path().isEmpty() ? tr("Recording") : QFileInfo(_audio->path()).fileName();
      trackLabel->setTextFormat(Qt::PlainText);
      trackLabel->setText(trackLabel->fontMetrics().elidedText(name, Qt::ElideMiddle, minimumWidth() - 12));
      trackLabel->setToolTip(name);
      trackLabel->setAccessibleName(name);
      trackLabel->setAlignment(Qt::AlignCenter);
      trackLabel->setStyleSheet("QLabel { background: palette(button); color: palette(button-text); padding: 6px 0; }");
      volumeSlider->setDoubleClickValue(AudioMix{}.volume);
      volumeSlider->setSliderHeadIcon(QIcon(":/data/icons/mixer-slider-handle-vertical.svg"));
      volumeSlider->setHilightColor(panSlider->scaleValueColor());
      volumeSlider->setAccessibleName(tr("Audio track volume"));
      panSlider->setAccessibleName(tr("Audio track balance"));
      muteBn->setAccessibleName(tr("Mute audio track"));
      soloBn->setAccessibleName(tr("Solo audio track"));
      setSelected(false);
      setMinimumHeight(minimumSizeHint().height());
      refresh();

      connect(_audio, &Audio::mixChanged, this, &MixerTrackAudio::refresh);
      connect(volumeSlider, &Awl::StyledSlider::valueChanged, this, &MixerTrackAudio::changeMix);
      connect(panSlider, &Awl::Knob::valueChanged, this, &MixerTrackAudio::changeMix);
      connect(muteBn, &QPushButton::toggled, this, &MixerTrackAudio::changeMix);
      connect(soloBn, &QPushButton::toggled, this, &MixerTrackAudio::changeMix);
      connect(volumeSlider, &Awl::StyledSlider::sliderPressed, this, &MixerTrackAudio::beginDrag);
      connect(volumeSlider, &Awl::StyledSlider::sliderReleased, this, &MixerTrackAudio::endDrag);
      connect(panSlider, &Awl::Knob::sliderPressed, this, &MixerTrackAudio::beginDrag);
      connect(panSlider, &Awl::Knob::sliderReleased, this, &MixerTrackAudio::endDrag);
      }

void MixerTrackAudio::refresh()
      {
      const AudioMix mix = _audio->mix();
      const QSignalBlocker volume(volumeSlider), pan(panSlider), mute(muteBn), solo(soloBn);
      volumeSlider->setValue(mix.volume);
      volumeSlider->setToolTip(tr("Volume: %1%").arg(mix.volume));
      panSlider->setValue(mix.pan);
      panSlider->setToolTip(tr("Balance: %1").arg(mix.pan));
      muteBn->setChecked(mix.mute);
      soloBn->setChecked(mix.solo);
      }

void MixerTrackAudio::changeMix()
      {
      if (!_score || !_audio || _score->audio() != _audio)
            return;
      if (!_selected)
            emit activated();
      AudioMix mix;
      mix.volume = qBound(0, qRound(volumeSlider->value()), 127);
      mix.pan = qBound(0, qRound(panSlider->value()), 127);
      mix.mute = muteBn->isChecked();
      mix.solo = soloBn->isChecked();
      if (mix == _audio->mix()) {
            refresh();
            return;
            }

      // The first move records the previous mix. Undo captures the final
      // value for redo, so the rest of an uninterrupted drag is one edit.
      UndoStack* stack = _score->undoStack();
      if (_dragging && _dragUndoState == stack->state() && !stack->isClean() && !stack->active()) {
            _audio->setMix(mix);
            return;
            }
      const bool ownCommand = !stack->active();
      if (ownCommand)
            _score->startCmd();
      _audio->undoChangeMix(_score, mix);
      if (ownCommand) {
            _score->endCmd();
            if (_dragging)
                  _dragUndoState = stack->state();
            }
      }

void MixerTrackAudio::beginDrag()
      {
      _dragging = true;
      _dragUndoState = -1;
      if (!_selected)
            emit activated();
      }

void MixerTrackAudio::endDrag()
      {
      _dragging = false;
      }

void MixerTrackAudio::mouseReleaseEvent(QMouseEvent*)
      {
      if (!_selected)
            emit activated();
      }

void MixerTrackAudio::setSelected(bool selected)
      {
      _selected = selected;
      const QString border = selected ? "solid palette(highlight)" : "outset palette(mid)";
      setStyleSheet(QString("#controlWidget { background: palette(button); border: 2px %1; }"
                            "#partLabel { color: palette(button-text); }").arg(border));
      }

}
