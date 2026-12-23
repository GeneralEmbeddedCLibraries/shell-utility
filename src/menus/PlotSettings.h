// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      PlotSettings.h
*@brief     Plot settings dialog
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/**
*@addtogroup PLOTSETTINGS_API
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
#ifndef PLOTSETTINGS_H
#define PLOTSETTINGS_H

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include <QDialog>

////////////////////////////////////////////////////////////////////////////////
// PlotSettings class
////////////////////////////////////////////////////////////////////////////////

namespace Ui {
class PlotSettings;
}

class PlotSettings : public QDialog
{
    Q_OBJECT

public:

    /**< Aggregated plot settings passed to/from the dialog */
    struct Settings
    {
        int   watchPeriod = 50;     // Device streaming period, ms
        int   windowS     = 30;     // Measurement window, s
        bool  autoYScale  = true;
        float yMin, yMax  = 0;
    };

    explicit PlotSettings(QWidget *parent = nullptr);
    ~PlotSettings();

    void           setSettings(const Settings &settings);
    const Settings getSettings(void);
    void           setRateLocked(const bool locked);

private slots:
    void on_applyBtn_clicked();
    void on_cancelBtn_clicked();
    void on_autoYScaleCheckBox_checkStateChanged(const Qt::CheckState &arg1);
    void on_yMinSpinBox_valueChanged         (double arg1);
    void on_yMaxSpinBox_valueChanged         (double arg1);

private:
    Ui::PlotSettings *ui;

    Settings settings;
};

#endif // PLOTSETTINGS_H

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
