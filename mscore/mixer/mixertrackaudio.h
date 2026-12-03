// SPDX-License-Identifier: GPL-2.0-only

#ifndef MS_MIXERTRACKAUDIO_H
#define MS_MIXERTRACKAUDIO_H

#include "ui_mixertrackchannel.h"

namespace Ms {

class Audio;
class MasterScore;

class MixerTrackAudio : public QWidget, private Ui::MixerTrackChannel {
      Q_OBJECT
      QPointer<MasterScore> _score;
      QPointer<Audio> _audio;
      bool _selected = false;
      bool _dragging = false;
      int _dragUndoState = -1;

      void refresh();
      void changeMix();
      void beginDrag();
      void endDrag();
      void mouseReleaseEvent(QMouseEvent*) override;

   signals:
      void activated();

   public:
      MixerTrackAudio(QWidget* parent, MasterScore*);
      bool selected() const { return _selected; }
      void setSelected(bool);
      };

}
#endif
