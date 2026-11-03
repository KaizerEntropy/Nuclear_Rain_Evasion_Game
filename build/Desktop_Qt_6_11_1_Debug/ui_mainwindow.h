/********************************************************************************
** Form generated from reading UI file 'mainwindow.ui'
**
** Created by: Qt User Interface Compiler version 6.11.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QWidget>
#include "my_label.h"

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QWidget *centralwidget;
    my_label *frame;
    QFrame *sidePanel;
    QLabel *titleLabel;
    QLabel *scoreLabel;
    QLabel *healthLabel;
    QLabel *levelLabel;
    QLabel *powerLabel;
    QLabel *controlsTitle;
    QLabel *controlsLabel;
    QLabel *itemsTitle;
    QPushButton *startButton;
    QPushButton *restartButton;
    QPushButton *exitButton;
    QPushButton *fullscreenButton;
    QLabel *statusLabel;
    QLabel *label;
    QFrame *lineFrame;
    QLabel *label_2;
    QStatusBar *statusbar;
    QMenuBar *menuBar;
    QToolBar *toolBar;

    void setupUi(QMainWindow *MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName("MainWindow");
        MainWindow->resize(1592, 896);
        centralwidget = new QWidget(MainWindow);
        centralwidget->setObjectName("centralwidget");
        frame = new my_label(centralwidget);
        frame->setObjectName("frame");
        frame->setGeometry(QRect(12, 12, 1231, 811));
        QSizePolicy sizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Expanding);
        sizePolicy.setHorizontalStretch(0);
        sizePolicy.setVerticalStretch(0);
        sizePolicy.setHeightForWidth(frame->sizePolicy().hasHeightForWidth());
        frame->setSizePolicy(sizePolicy);
        frame->setMinimumSize(QSize(900, 600));
        frame->setFrameShape(QFrame::Box);
        frame->setFrameShadow(QFrame::Plain);
        sidePanel = new QFrame(centralwidget);
        sidePanel->setObjectName("sidePanel");
        sidePanel->setGeometry(QRect(1260, 20, 291, 781));
        sidePanel->setMinimumSize(QSize(260, 600));
        sidePanel->setFrameShape(QFrame::StyledPanel);
        titleLabel = new QLabel(sidePanel);
        titleLabel->setObjectName("titleLabel");
        titleLabel->setGeometry(QRect(10, 15, 260, 24));
        titleLabel->setAlignment(Qt::AlignCenter);
        scoreLabel = new QLabel(sidePanel);
        scoreLabel->setObjectName("scoreLabel");
        scoreLabel->setGeometry(QRect(15, 49, 101, 18));
        healthLabel = new QLabel(sidePanel);
        healthLabel->setObjectName("healthLabel");
        healthLabel->setGeometry(QRect(115, 50, 85, 18));
        levelLabel = new QLabel(sidePanel);
        levelLabel->setObjectName("levelLabel");
        levelLabel->setGeometry(QRect(205, 50, 75, 18));
        powerLabel = new QLabel(sidePanel);
        powerLabel->setObjectName("powerLabel");
        powerLabel->setGeometry(QRect(15, 72, 260, 18));
        controlsTitle = new QLabel(sidePanel);
        controlsTitle->setObjectName("controlsTitle");
        controlsTitle->setGeometry(QRect(10, 120, 80, 18));
        controlsLabel = new QLabel(sidePanel);
        controlsLabel->setObjectName("controlsLabel");
        controlsLabel->setGeometry(QRect(-210, 230, 221, 23));
        itemsTitle = new QLabel(sidePanel);
        itemsTitle->setObjectName("itemsTitle");
        itemsTitle->setGeometry(QRect(10, 270, 106, 18));
        startButton = new QPushButton(sidePanel);
        startButton->setObjectName("startButton");
        startButton->setGeometry(QRect(35, 540, 210, 48));
        restartButton = new QPushButton(sidePanel);
        restartButton->setObjectName("restartButton");
        restartButton->setGeometry(QRect(35, 596, 210, 44));
        exitButton = new QPushButton(sidePanel);
        exitButton->setObjectName("exitButton");
        exitButton->setGeometry(QRect(35, 648, 210, 44));
        fullscreenButton = new QPushButton(sidePanel);
        fullscreenButton->setObjectName("fullscreenButton");
        fullscreenButton->setGeometry(QRect(35, 700, 210, 44));
        statusLabel = new QLabel(sidePanel);
        statusLabel->setObjectName("statusLabel");
        statusLabel->setGeometry(QRect(15, 816, 626, 18));
        statusLabel->setWordWrap(true);
        label = new QLabel(sidePanel);
        label->setObjectName("label");
        label->setGeometry(QRect(10, 135, 265, 135));
        lineFrame = new QFrame(sidePanel);
        lineFrame->setObjectName("lineFrame");
        lineFrame->setGeometry(QRect(10, 100, 271, 16));
        lineFrame->setFrameShape(QFrame::HLine);
        lineFrame->setFrameShadow(QFrame::Sunken);
        label_2 = new QLabel(sidePanel);
        label_2->setObjectName("label_2");
        label_2->setGeometry(QRect(10, 290, 265, 245));
        MainWindow->setCentralWidget(centralwidget);
        statusbar = new QStatusBar(MainWindow);
        statusbar->setObjectName("statusbar");
        MainWindow->setStatusBar(statusbar);
        menuBar = new QMenuBar(MainWindow);
        menuBar->setObjectName("menuBar");
        menuBar->setGeometry(QRect(0, 0, 1592, 23));
        MainWindow->setMenuBar(menuBar);
        toolBar = new QToolBar(MainWindow);
        toolBar->setObjectName("toolBar");
        MainWindow->addToolBar(Qt::ToolBarArea::TopToolBarArea, toolBar);

        retranslateUi(MainWindow);

        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow *MainWindow)
    {
        MainWindow->setWindowTitle(QCoreApplication::translate("MainWindow", "Nuclear Raindrop Evasion - Raster Graphics", nullptr));
        frame->setText(QString());
        titleLabel->setStyleSheet(QCoreApplication::translate("MainWindow", "font-size: 18px; font-weight: bold; color: #76ff03;", nullptr));
        titleLabel->setText(QCoreApplication::translate("MainWindow", "NUCLEAR RAINDROP EVASION", nullptr));
        scoreLabel->setText(QCoreApplication::translate("MainWindow", "Score: 0", nullptr));
        healthLabel->setText(QCoreApplication::translate("MainWindow", "Health: 5", nullptr));
        levelLabel->setText(QCoreApplication::translate("MainWindow", "Sector: 1", nullptr));
        powerLabel->setText(QCoreApplication::translate("MainWindow", "Gear: NONE", nullptr));
        controlsTitle->setStyleSheet(QCoreApplication::translate("MainWindow", "font-weight: bold;", nullptr));
        controlsTitle->setText(QCoreApplication::translate("MainWindow", "CONTROLS", nullptr));
        controlsLabel->setText(QString());
        itemsTitle->setStyleSheet(QCoreApplication::translate("MainWindow", "font-weight: bold;", nullptr));
        itemsTitle->setText(QCoreApplication::translate("MainWindow", "POWER-UPS", nullptr));
        startButton->setText(QCoreApplication::translate("MainWindow", "START GAME", nullptr));
        restartButton->setText(QCoreApplication::translate("MainWindow", "RESTART", nullptr));
        exitButton->setText(QCoreApplication::translate("MainWindow", "MENU", nullptr));
        fullscreenButton->setText(QCoreApplication::translate("MainWindow", "FULLSCREEN (F11)", nullptr));
        statusLabel->setText(QCoreApplication::translate("MainWindow", "Ready | SPACE or START to play", nullptr));
        label->setText(QCoreApplication::translate("MainWindow", "Left / A: Move Left\n"
"Right / D: Move Right\n"
"Space / W: Jump / Climb Up\n"
"Down / S: Climb Down\n"
"F11 / F: Fullscreen Toggle\n"
"P: Pause   R: Restart   Esc: Menu\n"
"GOAL: Climb UP & RIGHT to Shelter!", nullptr));
        label_2->setText(QCoreApplication::translate("MainWindow", "\360\237\244\226 Cyber-Drone: Friendly 30s pet!\n"
"\342\230\242 Fuel Rod: +150 score\n"
"\360\237\245\253 Rations: +250 score\n"
"\342\230\202 Lead Parasol: Short acid shield (14s)\n"
"\342\230\202 Hazmat Canopy: Medium shield (20s)\n"
"\342\230\202 Radiation Dome: Large shield (28s)\n"
"\342\234\232 Rad-Medkit: +1 health (max 6)\n"
"\342\232\241 Adrenaline: Speed boost\n"
"\360\237\233\241 Rad Shield: Blocks hazards & acid\n"
"\342\207\241 Exo-Booster: Super jump\n"
"\360\237\247\262 Scavenger Magnet: Pulls supplies\n"
"\342\230\243 Decontaminant: Neutralizes rain\n"
"2X Scavenge: Double score multiplier", nullptr));
        toolBar->setWindowTitle(QCoreApplication::translate("MainWindow", "toolBar", nullptr));
    } // retranslateUi

};

namespace Ui {
    class MainWindow: public Ui_MainWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H
