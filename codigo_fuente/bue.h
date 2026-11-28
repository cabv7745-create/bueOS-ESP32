#pragma once
#include <Arduino.h>
#include "usb_console_config.h"
#include "display.h"
namespace bue {
constexpr int LCD_CS=10, LCD_DC=9, LCD_RST=-1, SD_CS=5;
extern BueDisplay screen;
extern bool storage, kernelPresent;
void halBegin(); bool touch(int &x,int &y); void storageCheck();
bool uiOverlayAllowed();
void uiBegin(); void uiTick(bool tap,int x,int y); void home();
void recoveryBegin(); void recoveryTick(); void commandTick();
}
#include "build_role.h"
namespace bue {
void systemAction(int action); void systemScreen();
void bootSplash(); void mirrorText(bool enabled);
bool recoveryRole();
}

namespace bue { bool rescueActive(); void storagePrepare(); void requestRepair(bool eraseAll); bool extrasTick(bool tap,int x,int y); void extrasOpen(int page); }

#include <FS.h>
namespace bue { extern bool filesReady; fs::FS& files(); bool downloadApp(); }

namespace bue { void touchTrace(bool enabled); bool appUploadStart(); void appUploadStop(); void appUploadTick(); }

namespace bue { void recoveryMenu(); bool recoveryInput(bool tap,int x,int y); void rebootSystem(bool recovery=false); }

namespace bue { void notifyUpdate(const String& text); bool notificationInput(bool down,int x,int y); void browserOpen(const String& url="http://example.com/"); bool browserInput(bool down,int x,int y); void launchGame(); }

namespace bue {void installedPanel();bool usbFileCommand(const char* line);void usbFilesEnable(bool enabled);}

namespace bue {void radioOpen();bool radioInput(bool tap,int x,int y);void radioTick();}

namespace bue {void touchCalibrationStart();void touchCalibrationCancel();bool touchCalibrationInput(bool down);}

namespace bue {void uiCancelTouch();}

namespace bue { bool touchInputCancelled(); void notificationCancelTouch(); void desktopCancelTouch(); void browserCancelTouch(); }

namespace bue {bool graphicsActive();void graphicsOpen();bool graphicsInput(bool tap,int x,int y);}

namespace bue {void emulatorOpen();void pcGameOpen();void vncOpen();void vncViewerOpen();bool vncInput(bool down,int x,int y);void vncTick();uint8_t touchSensitivity();bool touchSensitivitySet(uint8_t value);}

namespace bue {void statusBegin();void statusTick();void statusReady();void statusTransfer();void statusPanic();bool storagePrepareChecked();}

namespace bue {bool usbUpdateCommand(const char*);bool usbUpdateActive();void usbUpdateTick();}
