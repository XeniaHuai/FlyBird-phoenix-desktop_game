QT += core gui widgets multimedia
CONFIG += c++17

# 每个文件单独一行，不用反斜杠续行，避免 Windows 下 CRLF 行尾导致 qmake 漏文件
SOURCES += audiomanager.cpp
SOURCES += bird.cpp
SOURCES += pipe.cpp
SOURCES += pickup.cpp
SOURCES += fx.cpp
SOURCES += gamescene.cpp
SOURCES += gamecontroller.cpp
SOURCES += scorecounter.cpp
SOURCES += gameconfig.cpp
SOURCES += main.cpp

HEADERS += audiomanager.h
HEADERS += bird.h
HEADERS += pipe.h
HEADERS += pickup.h
HEADERS += fx.h
HEADERS += gamescene.h
HEADERS += gamecontroller.h
HEADERS += scorecounter.h
HEADERS += gameconfig.h

RESOURCES += qrc.qrc
