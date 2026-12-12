QT += core gui qml quick quickcontrols2 network dbus svg

CONFIG += c++17 release
TARGET = personal-vault
TEMPLATE = app

INCLUDEPATH += src

HEADERS += \
    src/backend.h \
    src/cli.h \
    src/configstore.h \
    src/filepicker.h \
    src/gocryptfsrunner.h \
    src/askpassserver.h \
    src/mounttable.h \
    src/notifier.h \
    src/portalfilepicker.h \
    src/sessionmonitor.h \
    src/singleinstance.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/cli.cpp \
    src/configstore.cpp \
    src/gocryptfsrunner.cpp \
    src/askpassserver.cpp \
    src/mounttable.cpp \
    src/notifier.cpp \
    src/portalfilepicker.cpp \
    src/sessionmonitor.cpp \
    src/singleinstance.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc

OTHER_FILES += \
    src/Main.qml \
    src/components/*.qml \
    src/strings.js \
    src/i18n/*.json

isEmpty(PREFIX): PREFIX = /usr

target.path = $$PREFIX/bin

desktop.files = pkgbuild/personal-vault.desktop
desktop.path = $$PREFIX/share/applications

icon.files = pkgbuild/personal-vault.svg
icon.path = $$PREFIX/share/icons/hicolor/scalable/apps

license.files = LICENSE
license.path = $$PREFIX/share/licenses/personal-vault

INSTALLS += target desktop icon license
