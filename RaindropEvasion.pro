QT += core gui widgets multimedia

CONFIG += c++17
TEMPLATE = app
TARGET = RaindropEvasion

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    my_label.cpp

HEADERS += \
    mainwindow.h \
    my_label.h

FORMS += \
    mainwindow.ui

# The game deliberately uses a QImage framebuffer and custom raster
# algorithms. QPainter is used only to present the completed framebuffer.

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
