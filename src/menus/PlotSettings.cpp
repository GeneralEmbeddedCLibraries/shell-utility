// Copyright (c) 2026 Ziga Miklosic
// All Rights Reserved
// This software is under MIT licence (https://opensource.org/licenses/MIT)
////////////////////////////////////////////////////////////////////////////////
/**
*@file      PlotSettings.cpp
*@brief     Plot settings dialog
*@author    Ziga Miklosic
*@email     ziga.miklosic@gmail.com
*@date      23.12.2026
*/
////////////////////////////////////////////////////////////////////////////////
/*!
* @addtogroup PLOTSETTINGS
* @{ <!-- BEGIN GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
// Includes
////////////////////////////////////////////////////////////////////////////////
#include "PlotSettings.h"
#include "ui_PlotSettings.h"

#include "GuiCommon.h"

#include <QLayout>
#include <QMessageBox>

////////////////////////////////////////////////////////////////////////////////
// Definitions
////////////////////////////////////////////////////////////////////////////////

// Selectable sample rates, all an exact multiple of the device's 10 ms period step
static const double PLOTSETTINGS_RATES_HZ[] = { 100.0, 50.0, 25.0, 20.0, 10.0, 5.0, 2.0, 1.0, 0.5, 0.2, 0.1 };

////////////////////////////////////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    PlotSettings Constructor
*
*           Initialises the dialog, locks the window size, and sets default
*           control states (auto Y-scale checked, manual Y limits disabled).
*
* @param[in]    parent  - Parent widget
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
PlotSettings::PlotSettings(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::PlotSettings)
{
    ui->setupUi(this);

    // Prevent resizing, size follows the content
    layout()->setSizeConstraint( QLayout::SetFixedSize );

    // Only rates the device streams exactly: watch_rate takes the period in
    // 10 ms steps (10 .. 60000 ms), item data is that period
    for ( const double hz : PLOTSETTINGS_RATES_HZ )
    {
        ui->sampleRateComboBox->addItem( QString( "%1 Hz" ).arg( hz ), qRound( 1000.0 / hz ));
    }

    ui->autoYScaleCheckBox->setCheckState( Qt::Checked );
    ui->yMaxSpinBox->setEnabled( false );
    ui->yMinSpinBox->setEnabled( false );

    ui->cancelBtn->setProperty( "secondary", true );
    ui->hintLabel->setProperty( "hint", true );

    // Same look as the page cards
    this->setStyleSheet(R"(
    QDialog
    {
        background-color: #252526;
    }

    QLabel, QCheckBox
    {
        background-color: transparent;
        color: #e9f0f0;
        font-family: "Montserrat";
        font-size:   14px;
        font-weight: normal;
    }

    QLabel[hint="true"]
    {
        color: #95a6a6;
        font-size:   12px;
    }

    QCheckBox:disabled
    {
        color: #546670;
    }

    QDoubleSpinBox, QSpinBox, QComboBox
    {
        background-color: #1e1e1e;
        color: #e9f0f0;
        border: 1px solid #3c3c3c;
        border-radius: 4px;
        padding: 4px 8px;
        font-family: "Montserrat";
        font-size:   14px;
        font-weight: normal;
        min-width: 160px;
    }

    QDoubleSpinBox:disabled, QSpinBox:disabled, QComboBox:disabled
    {
        color: #546670;
        background-color: #2d2d2d;
    }

    QComboBox::drop-down
    {
        border: none;
        width: 24px;
    }

    QComboBox::down-arrow
    {
        image: url(:/icons/chevron_down.png);
        width:  10px;
        height: 10px;
    }

    /* Step buttons stacked at the right end, the text keeps clear of them */
    QDoubleSpinBox, QSpinBox
    {
        padding-right: 30px;
    }

    QDoubleSpinBox::up-button, QSpinBox::up-button,
    QDoubleSpinBox::down-button, QSpinBox::down-button
    {
        subcontrol-origin: border;
        width: 24px;
        background-color: #2d2d2d;
        border: none;
        border-left: 1px solid #3c3c3c;
    }

    QDoubleSpinBox::up-button, QSpinBox::up-button
    {
        subcontrol-position: top right;
        border-top-right-radius: 4px;
    }

    QDoubleSpinBox::down-button, QSpinBox::down-button
    {
        subcontrol-position: bottom right;
        border-top: 1px solid #3c3c3c;
        border-bottom-right-radius: 4px;
    }

    QDoubleSpinBox::up-button:hover, QSpinBox::up-button:hover,
    QDoubleSpinBox::down-button:hover, QSpinBox::down-button:hover
    {
        background-color: #3c3c3c;
    }

    QDoubleSpinBox::up-button:pressed, QSpinBox::up-button:pressed,
    QDoubleSpinBox::down-button:pressed, QSpinBox::down-button:pressed
    {
        background-color: #4a4a4a;
    }

    QDoubleSpinBox::up-arrow, QSpinBox::up-arrow
    {
        image: url(:/icons/chevron_up.png);
        width:  10px;
        height: 10px;
    }

    QDoubleSpinBox::down-arrow, QSpinBox::down-arrow
    {
        image: url(:/icons/chevron_down.png);
        width:  10px;
        height: 10px;
    }

    QDoubleSpinBox::up-arrow:disabled, QSpinBox::up-arrow:disabled,
    QDoubleSpinBox::down-arrow:disabled, QSpinBox::down-arrow:disabled
    {
        image: none;
    }

    QComboBox QAbstractItemView
    {
        background-color: #252526;
        color: #e9f0f0;
        border: 1px solid #3c3c3c;
        selection-background-color: #297aa0;
        selection-color: #ffffff;
        outline: none;
    }

    QFrame[frameShape="4"]
    {
        color: #3c3c3c;
        background-color: #3c3c3c;
        max-height: 1px;
        border: none;
    }

    QPushButton
    {
        border-radius: 4px;
        padding: 6px 20px;
        min-width: 90px;
        font-family: "Montserrat";
        font-size:   14px;
    }

    QPushButton[secondary="true"]
    {
        background-color: #3c3c3c;
        color: #e9f0f0;
        font-weight: normal;
    }

    QPushButton[secondary="true"]:hover
    {
        background-color: #4a4a4a;
    }
)");
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    PlotSettings Destructor
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
PlotSettings::~PlotSettings()
{
    delete ui;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Apply a settings struct to all dialog controls
*
* @param[in]    settings    - Settings to display in the dialog
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotSettings::setSettings(const Settings &settings)
{
    this->settings = settings;

    // Period set on the device (e.g. by another tool) that is not in the list
    int idx = ui->sampleRateComboBox->findData( settings.watchPeriod );
    if ( idx < 0 )
    {
        ui->sampleRateComboBox->addItem( QString( "%1 Hz (device)" ).arg( 1000.0 / settings.watchPeriod, 0, 'g', 4 ),
                                         settings.watchPeriod );
        idx = ui->sampleRateComboBox->count() - 1;
    }
    ui->sampleRateComboBox->setCurrentIndex( idx );
    ui->windowSpinBox->setValue( settings.windowS );

    ui->autoYScaleCheckBox->setCheckState( settings.autoYScale ? Qt::Checked : Qt::Unchecked );
    ui->yMaxSpinBox->setValue( settings.yMax );
    ui->yMinSpinBox->setValue( settings.yMin );

    // Limits are only used with auto scale off
    ui->yMaxSpinBox->setEnabled( !settings.autoYScale );
    ui->yMinSpinBox->setEnabled( !settings.autoYScale );
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Lock the sample rate (a recording has a fixed period)
*
* @param[in]    locked  - True: the sample rate cannot be changed
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotSettings::setRateLocked(const bool locked)
{
    ui->sampleRateComboBox->setEnabled( !locked );
    ui->sampleRateComboBox->setToolTip( locked ? "Fixed while recording" : QString());
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Retrieve the current settings from the dialog
*
* @return   Settings struct populated from the dialog controls
*/
////////////////////////////////////////////////////////////////////////////////
const PlotSettings::Settings PlotSettings::getSettings()
{
    return this->settings;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Apply button clicked — accept and close the dialog
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotSettings::on_applyBtn_clicked()
{
    const bool autoY = ui->autoYScaleCheckBox->isChecked();

    if ( !autoY && ( ui->yMinSpinBox->value() >= ui->yMaxSpinBox->value()))
    {
        QMessageBox::warning( this, "Plot settings", "Y max must be larger than Y min." );
        return;
    }

    this->settings.watchPeriod = ui->sampleRateComboBox->currentData().toInt();
    this->settings.windowS     = ui->windowSpinBox->value();
    this->settings.autoYScale  = autoY;
    this->settings.yMin        = static_cast<float>( ui->yMinSpinBox->value());
    this->settings.yMax        = static_cast<float>( ui->yMaxSpinBox->value());

    accept();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Cancel button clicked — close without changes
*
* @return   void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotSettings::on_cancelBtn_clicked()
{
    reject();
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Auto Y-scale checkbox state changed — enable/disable manual limits
*
* @param[in]    arg1    - New checkbox state
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotSettings::on_autoYScaleCheckBox_checkStateChanged(const Qt::CheckState &arg1)
{
    this->settings.autoYScale = (bool) ( Qt::Checked == arg1 );

    if ( Qt::Checked == arg1 )
    {
        // Auto Y-scale active — disable manual limit controls
        ui->yMaxSpinBox->setEnabled( false );
        ui->yMinSpinBox->setEnabled( false );
    }
    else
    {
        // Manual Y range — enable limit controls
        ui->yMaxSpinBox->setEnabled( true );
        ui->yMinSpinBox->setEnabled( true );
    }
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Y-min spin box value changed
*
* @param[in]    arg1    - New Y minimum value
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotSettings::on_yMinSpinBox_valueChanged(double arg1)
{
    this->settings.yMin = (float) arg1;
}

////////////////////////////////////////////////////////////////////////////////
/*!
* @brief    Y-max spin box value changed
*
* @param[in]    arg1    - New Y maximum value
* @return       void
*/
////////////////////////////////////////////////////////////////////////////////
void PlotSettings::on_yMaxSpinBox_valueChanged(double arg1)
{
    this->settings.yMax = (float) arg1;
}

////////////////////////////////////////////////////////////////////////////////
/**
* @} <!-- END GROUP -->
*/
////////////////////////////////////////////////////////////////////////////////
