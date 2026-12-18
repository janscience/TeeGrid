#include <TeeGridBanner.h>
#include <Wire.h>
#include <ControlPCM186x.h>
#include <InputTDM.h>
#include <SDCard.h>
#include <RTClockDS1307.h>
#include <DeviceID.h>
#include <Blink.h>
#include <MicroConfig.h>
#include <LoggerSettings.h>
#include <BlinkSettings.h>
#include <InputTDMSettings.h>
#include <Electrodes.h>
#include <SetupPCM.h>
#include <InputMenu.h>
#include <RTClockMenu.h>
#include <SDCardMenu.h>
#include <DiagnosticMenu.h>
#include <TeensyBoard.h>
#include <Logger.h>

// Default settings: ----------------------------------------------------------
// (may be overwritten by config file logger.cfg)
#define NCHANNELS      16       // number of channels (even, from 2 to 16)
#define SAMPLING_RATE  24000    // samples per second and channel in Hertz
#define PREGAIN        10.0     // gain factor of preamplifier
#define GAIN           20.0     // dB

#define LABEL          "logger"               // may be used for naming files
#define DEVICEID       -1                     // may be used for naming files
#define PATH           "LABELID2-SDATETIMEM"  // folder where to store the recordings, may include LABEL, ID, IDA, DATE, SDATE, TIME, STIME, DATETIME, SDATETIME, NUM
#define FILENAME       "LABELID2-SDATETIME"   // ".wav" is appended, may include LABEL, ID, IDA, DATE, SDATE, TIME, STIME, DATETIME, SDATETIME, ANUM, NUM
#define FILE_SAVE_TIME 10*60    // seconds
#define INITIAL_DELAY  10       // seconds
#define RANDOM_BLINKS    false    // set to true for blinking the status LED randomly (sync LED is always blinked randomly)
#define BLINK_TIMEOUT    0      // time after which internal LEDs are switched off in seconds
#define SYNC_TIMEOUT     0      // time after which synchronization LED is switched off in seconds

// ----------------------------------------------------------------------------

#define LED_PIN        26       // R4.1
//#define LED_PIN      27       // R4.2

#define CAN_SHDN_PIN   37      // R4.1 CAN shutdown pin

// Device ID pins:
int DIPPins[] = { 34, 35, 36, 37, -1 };


// ----------------------------------------------------------------------------

#define SOFTWARE      "TeeGrid R4-logger v3.6"

EXT_DATA_BUFFER(AIBuffer, NAIBuffer, 16*512*256)
InputTDM aidata(AIBuffer, NAIBuffer);
#define NPCMS 4
ControlPCM186x pcm1(Wire, PCM186x_I2C_ADDR1, InputTDM::TDM1);
ControlPCM186x pcm2(Wire, PCM186x_I2C_ADDR2, InputTDM::TDM1);
ControlPCM186x pcm3(Wire1, PCM186x_I2C_ADDR1, InputTDM::TDM2);
ControlPCM186x pcm4(Wire1, PCM186x_I2C_ADDR2, InputTDM::TDM2);
Device *pcms[NPCMS] = {&pcm1, &pcm2, &pcm3, &pcm4};

RTClockDS1307 rtclock;
DeviceID deviceid(DEVICEID);
Blink blink("status", LED_PIN, true, LED_BUILTIN, false);
SDCard sdcard;

Config config("logger.cfg", &sdcard);
LoggerSettings settings(config, LABEL, DEVICEID, PATH, FILENAME,
                        FILE_SAVE_TIME, INITIAL_DELAY);
InputTDMSettings aisettings(config, SAMPLING_RATE, NCHANNELS, GAIN, PREGAIN);
BlinkSettings blinksettings(config, RANDOM_BLINKS, BLINK_TIMEOUT, SYNC_TIMEOUT);
Electrodes electrodes(config);

RTClockMenu datetime_menu(config, rtclock);
ConfigurationMenu configuration_menu(config, sdcard);
SDCardMenu sdcard_menu(config, sdcard);
FirmwareMenu firmware_menu(config, sdcard);
InputMenu input_menu(config, aidata, aisettings, pcms, NPCMS, R4SetupPCMs);
DiagnosticMenu diagnostic_menu(config, &pcm1, &pcm2, &pcm3, &pcm4, &rtclock);
DeviceIDAction deviceid_act(diagnostic_menu, &deviceid); 
Menu ampl_info(diagnostic_menu, "Amplifier board", Action::StreamIO | Action::Report);
HelpAction help_act(config, "Help");

Logger logger(aidata, sdcard, rtclock, blink);


void setupMenu() {
  settings.setDeviceIDDevice();
  blinksettings.enable("RandomBlinks");
  blinksettings.enable("BlinkTimeout");
  blinksettings.enable("SyncTimeout");
  aisettings.setRateSelection(ControlPCM186x::SamplingRates,
                              ControlPCM186x::MaxSamplingRates);
  aisettings.enable("Pregain");
  sdcard_menu.CleanRecsAct.setRemove(true);
}


bool setupBoard() {
  Wire.begin();
  Wire1.begin();
  rtclock.begin();
  rtclock.check();
  bool R41b = (strncmp(rtclock.chip(), "DS", 2) == 0);
  if (R41b) {
     deviceid.setPins(DIPPins);
     ampl_info.addConstString("Version", "R4.1b");
  }
  else {
     logger.powerDownCAN(CAN_SHDN_PIN);
     ampl_info.addConstString("Version", "R4.1");
  }
  sdcard.begin();
  return R41b;
}


// -----------------------------------------------------------------------------

void setup() {
  blink.switchOn();
  setupMenu();
  Serial.begin(9600);
  while (!Serial && millis() < 2000) {};
  printTeeGridBanner(SOFTWARE);
  bool R41b = setupBoard();
  logger.configure(config);
  logger.setCPUSpeed(aisettings.rate());
  deviceid.setID(settings.deviceID());
  if (R41b && deviceid.id() == -1)
    deviceid.read();
  settings.preparePaths(deviceid);
  R4SetupPCMs(aidata, aisettings, pcms, NPCMS);
  logger.startInput(aisettings.nchannels(), &config);
  logger.setup(settings.path(), settings.fileName(),
               SOFTWARE, blinksettings.randomBlinks(),
    	       blinksettings.blinkTimeout(),
	       blinksettings.syncTimeout());
  logger.initialDelay(settings.initialDelay());
  diagnostic_menu.updateCPUSpeed();
  logger.start(settings.fileTime(), config, ampl_info);
}


void loop() {
  logger.update();
}
