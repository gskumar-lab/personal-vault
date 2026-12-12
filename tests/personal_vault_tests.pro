QT += core gui qml quick quickcontrols2 testlib dbus svg
CONFIG += c++17 testcase console
TARGET = personal_vault_tests
TEMPLATE = app

INCLUDEPATH += ../src ../tests/fakes

HEADERS += \
    ../src/backend.h \
    ../src/cli.h \
    ../src/configstore.h \
    ../src/filepicker.h \
    ../src/gocryptfsrunner.h \
    ../src/askpassserver.h \
    ../src/mounttable.h \
    ../src/notifier.h \
    ../src/portalfilepicker.h \
    ../src/sessionmonitor.h \
    ../src/singleinstance.h \
    ../src/theme.h \
    ../src/translator.h \
    fakes/fakegocryptfsrunner.h \
    fakes/fakemounttable.h \
    fakes/fakenotifier.h \
    fakes/fakefilepicker.h

SOURCES += \
    personal_vault_tests.cpp \
    ../src/backend.cpp \
    ../src/cli.cpp \
    ../src/configstore.cpp \
    ../src/gocryptfsrunner.cpp \
    ../src/askpassserver.cpp \
    ../src/mounttable.cpp \
    ../src/notifier.cpp \
    ../src/portalfilepicker.cpp \
    ../src/sessionmonitor.cpp \
    ../src/singleinstance.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp

RESOURCES += ../src/resources.qrc
