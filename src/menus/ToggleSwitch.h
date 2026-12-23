// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      ToggleSwitch.h
*@brief     Checkbox drawn as an animated on/off switch
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup TOGGLESWITCH_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef TOGGLESWITCH_H
#define TOGGLESWITCH_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QCheckBox>

class QPainter;
class QVariantAnimation;

////////////////////////////////////////////////////////////////////////////////
// ToggleSwitch class
////////////////////////////////////////////////////////////////////////////////

/**
 *  Used in .ui files as a promoted QCheckBox (and in code instead of one).
 *
 *  Behaves exactly like a QCheckBox (signals, checked state, text), only
 *  painted as a rounded track with a sliding knob, followed by its text.
 *  Text font and colour come from the stylesheet QCheckBox rules.
 */
class ToggleSwitch : public QCheckBox
{
    Q_OBJECT

public:
    explicit ToggleSwitch(QWidget *parent = nullptr);
    explicit ToggleSwitch(const QString &text, QWidget *parent = nullptr);

    QSize sizeHint          (void) const override;
    QSize minimumSizeHint   (void) const override;

    void          setSwitchOnRight (const bool right);

    static QSizeF trackSize   (void);
    static void   paintSwitch (QPainter *p, const QRectF &track, const qreal position,
                               const bool enabled, const bool hover);

protected:
    void paintEvent (QPaintEvent *event) override;
    bool hitButton  (const QPoint &pos) const override;
    void enterEvent (QEnterEvent *event) override;
    void leaveEvent (QEvent *event) override;

private:
    QVariantAnimation  *m_anim;
    qreal               m_position  = 0.0;      // Knob, 0.0 off .. 1.0 on
    bool                m_hover     = false;
    bool                m_switchOnRight = false;   // Text first, switch at the right edge

    void init       (void);
    void moveKnob   (bool checked);
};

#endif // TOGGLESWITCH_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
