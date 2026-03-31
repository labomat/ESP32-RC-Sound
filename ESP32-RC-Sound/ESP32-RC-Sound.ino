/*
   ESP32-RC-Sound
   Ziege-One (Der RC-Modellbauer)
   modified for iBus
 
 ESP32 + SD + S2I Audio

 /////Pin Belegung////
 GPIO 13: Wifi Pin
 GPIO 14: Hardware Pin
 GPIO 27: 
 GPIO 33: 
 GPIO 32: 
 GPIO 15: 
 GPIO 16: Input 1
 GPIO 17: Input 2
 GPIO 22: Input 3
 GPIO 00: Input 4
 GPIO 02: Input 5  
 GPIO 04: Input 6

 GPIO 05: SD_CS
 GPIO 18: SD_CLK  
 GPIO 19: SD_MISO
 GPIO 23: SD_MOSI

 GPIO 21: I2S_DOUT
 GPIO 25: I2S_LRC
 GPIO 26: I2S_BCLK

 */

#include <Arduino.h>
#include "XT_I2S_Audio.h"
#include <WiFi.h>
#include <EEPROM.h>
#include <FlyskyIBUS.h>

const float Version = 0.36.1; // Software Version

// EEprom

#define EEPROM_SIZE 132

#define adr_eprom_Source_Speed_Sound_0        4
#define adr_eprom_Source_Start_Sound_0        8
#define adr_eprom_Source_Start_Sound_1        12
#define adr_eprom_Source_Start_Sound_2        16
#define adr_eprom_Source_Start_Sound_3        20
#define adr_eprom_Source_Start_Sound_4        24
#define adr_eprom_Source_Start_Sound_5        28
#define adr_eprom_Source_Start_Sound_6        32
#define adr_eprom_Source_Start_Sound_7        36
#define adr_eprom_Source_Start_Sound_8        40
#define adr_eprom_Source_throttle_mode        44
#define adr_eprom_Min_Speed_Sound_0           48
#define adr_eprom_Max_Speed_Sound_0           52
#define adr_eprom_Volumen_Sound_0             56
#define adr_eprom_Volumen_Sound_1             60
#define adr_eprom_Volumen_Sound_2             64
#define adr_eprom_Volumen_Sound_3             68
#define adr_eprom_Volumen_Sound_4             72
#define adr_eprom_Volumen_Sound_5             76
#define adr_eprom_Volumen_Sound_6             80
#define adr_eprom_Volumen_Sound_7             84
#define adr_eprom_Volumen_Sound_8             88
#define adr_eprom_RepeatForever               92
#define adr_eprom_sbus_channel_einkanal       96
#define adr_eprom_sbus_channel_einkanal_mode  100
#define adr_eprom_shutdowndelay               104
#define adr_eprom_engine_on_toogle            108
#define adr_eprom_Source_Ebenen_Um_Kanal      112
#define adr_eprom_Source_Ebenen_Kanal         116
#define adr_eprom_throttle_ramp               120
#define adr_eprom_throttle_dead_band          124
#define adr_eprom_Hardware_Config             128

int Hardware_Config;
int Source_Speed_Sound_0;
int Min_Speed_Sound_0;
int Max_Speed_Sound_0;
int Source_Start_Sound[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
bool Source_Start_Sound_OK[9] = {false, false, false, false, false, false, false, false, false};
int Volumen_Sound[9] = {100, 100, 100, 100, 100, 100, 100, 100, 100};

bool Sound_on[9]     = {false, false, false, false, false, false, false, false, false};
bool Sound_play[9]   = {false, false, false, false, false, false, false, false, false};
bool Sound_on_web[9] = {false, false, false, false, false, false, false, false, false};

bool Sound_on_Motor;
bool Sound_on_Motor_state;

int RepeatForever = 0;

// EinKanalModus
int sbus_channel_einkanal = 4;
bool sbus_channel_einkanal_mode = false;
uint16_t einkanal_Data;

// EbenenUmschaltung
int Source_Ebenen_Um_Kanal;
int Source_Ebenen_Um_Kanal_wert = 0;
int Source_Ebenen_Kanal;
int Source_Ebenen_Kanal_wert = 0;
uint16_t ebenenkanal_Data = 99;

// SD Card 
#define SD_CS 5

// I2S Audio
#define I2S_DOUT 21
#define I2S_BCLK 26
#define I2S_LRC  25

// Pins
volatile unsigned char WifiPin = 13;
volatile unsigned char LedPin = 2;
volatile unsigned char Input_Pin[6] = {16, 17, 22, 0, 2, 4};

// Motor
bool throttle_mode; 
bool engine_break;
bool engine_on_toogle;
int shutdowndelay = 15;
unsigned long shutdown_timer;
volatile uint8_t engine_State = 0;
enum Engine_State
{
  OFF,
  STARTING,
  RUNNING,
  STOPPING,
};

// Ramp
unsigned long previousTime_ramp = 0;
float last_throttle = 0;
int throttle_ramp = 20;
float throttle;      
int throttle_dead_band = 10;

// Wlan
const char* ssid     = "ESP32-RC-Sound";
const char* password = "123456789";

WiFiServer server(80);

#define HEADER_BUF_SIZE 1024
static char header_buf[HEADER_BUF_SIZE];
static int  header_len = 0;

String valueString = String(5);
int pos1 = 0;
int pos2 = 0;

int Menu = 0;

unsigned long currentTime  = millis();
unsigned long previousTime = 0;
const long timeoutTime = 2000;

// iBus
#define IBUS_RX 16
#define IBUS_TX 17
FlyskyIBUS ibus;
uint16_t ibus_ch[16] = {1500,1500,1500,1500,1500,1500,1500,1500,
                         1500,1500,1500,1500,1500,1500,1500,1500};


bool SBUS_OK = false;
bool ibus_frame_received = false;   // internes Flag: Frame empfangen

// I2S 
XT_I2S_Class I2SAudio(I2S_LRC, I2S_BCLK, I2S_DOUT, I2S_NUM_0);

// Sounds
XT_Wav_Class Sound_loop("/loop.wav");
XT_Wav_Class Sound_shut("/shut.wav");
XT_Wav_Class Sound_start("/start.wav");
XT_Wav_Class Sound1("/sound1.wav");
XT_Wav_Class Sound2("/sound2.wav");
XT_Wav_Class Sound3("/sound3.wav");
XT_Wav_Class Sound4("/sound4.wav");
XT_Wav_Class Sound5("/sound5.wav");
XT_Wav_Class Sound6("/sound6.wav");
XT_Wav_Class Sound7("/sound7.wav");
XT_Wav_Class Sound8("/sound8.wav");

// PWM Interrupts
volatile unsigned int PWM_pulse_width[6] = {3000, 3000, 3000, 3000, 3000, 3000};  
volatile unsigned int PWM_prev_time[6]   = {0, 0, 0, 0, 0, 0}; 

void PWM_UP_0()   { attachInterrupt(digitalPinToInterrupt(Input_Pin[0]), &PWM_DOWN_0, FALLING); PWM_prev_time[0] = micros(); }
void PWM_DOWN_0() { attachInterrupt(digitalPinToInterrupt(Input_Pin[0]), &PWM_UP_0,   RISING);  PWM_pulse_width[0] = micros() - PWM_prev_time[0]; }
void PWM_UP_1()   { attachInterrupt(digitalPinToInterrupt(Input_Pin[1]), &PWM_DOWN_1, FALLING); PWM_prev_time[1] = micros(); }
void PWM_DOWN_1() { attachInterrupt(digitalPinToInterrupt(Input_Pin[1]), &PWM_UP_1,   RISING);  PWM_pulse_width[1] = micros() - PWM_prev_time[1]; }
void PWM_UP_2()   { attachInterrupt(digitalPinToInterrupt(Input_Pin[2]), &PWM_DOWN_2, FALLING); PWM_prev_time[2] = micros(); }
void PWM_DOWN_2() { attachInterrupt(digitalPinToInterrupt(Input_Pin[2]), &PWM_UP_2,   RISING);  PWM_pulse_width[2] = micros() - PWM_prev_time[2]; }
void PWM_UP_3()   { attachInterrupt(digitalPinToInterrupt(Input_Pin[3]), &PWM_DOWN_3, FALLING); PWM_prev_time[3] = micros(); }
void PWM_DOWN_3() { attachInterrupt(digitalPinToInterrupt(Input_Pin[3]), &PWM_UP_3,   RISING);  PWM_pulse_width[3] = micros() - PWM_prev_time[3]; }
void PWM_UP_4()   { attachInterrupt(digitalPinToInterrupt(Input_Pin[4]), &PWM_DOWN_4, FALLING); PWM_prev_time[4] = micros(); }
void PWM_DOWN_4() { attachInterrupt(digitalPinToInterrupt(Input_Pin[4]), &PWM_UP_4,   RISING);  PWM_pulse_width[4] = micros() - PWM_prev_time[4]; }
void PWM_UP_5()   { attachInterrupt(digitalPinToInterrupt(Input_Pin[5]), &PWM_DOWN_5, FALLING); PWM_prev_time[5] = micros(); }
void PWM_DOWN_5() { attachInterrupt(digitalPinToInterrupt(Input_Pin[5]), &PWM_UP_5,   RISING);  PWM_pulse_width[5] = micros() - PWM_prev_time[5]; }

// Vorwärtsdeklarationen
void Config();
void Webpage();
void EEprom_Load();
void EEprom_Save();
void SDCardInit();
void LoadFiles();
void einkanalFunction();
void ebenenFunction();
void Reset_all();
void set_sbus();
void set_pwm();
void set_pin();
float ramp_throttle(float);
float floatMap(float, float, float, float, float);

#define DEBUG 0

#if DEBUG
  #define DEBUG_PRINT(x)    Serial.print(x)
  #define DEBUG_PRINTLN(x)  Serial.println(x)
#else
  #define DEBUG_PRINT(x)
  #define DEBUG_PRINTLN(x)
#endif

// ======== Setup =======================================
void setup()
{
  Serial.begin(115200);
  EEPROM.begin(EEPROM_SIZE);
  EEprom_Load();

  // =====================================================================
  // FIX 3 – EEPROM-Sanity-Check: Wenn gespeicherte Werte ungültig sind
  // (z.B. nach erstem Flashen = 0xFFFFFFFF), Werkseinstellung laden.
  // =====================================================================
  if (Source_Start_Sound[0] < 0 || Source_Start_Sound[0] > 999 ||
      Volumen_Sound[0] < 0    || Volumen_Sound[0] > 200        ||
      Min_Speed_Sound_0 < 0   || Min_Speed_Sound_0 > 600       ||
      Max_Speed_Sound_0 < 0   || Max_Speed_Sound_0 > 600)
  {
    DEBUG_PRINTLN("EEPROM ungueltig – Werkseinstellung geladen.");
    Reset_all();
  }

  Serial2.begin(115200, SERIAL_8N1, IBUS_RX, IBUS_TX);
  ibus.begin();
  DEBUG_PRINTLN("FlySky IBUS gestartet!");

  if (Hardware_Config == 0)
  {
    DEBUG_PRINTLN("Config V1");
    Input_Pin[0] = 16;
    Input_Pin[1] = 17;
    Input_Pin[2] = 22;
    Input_Pin[3] =  0;
    Input_Pin[4] =  2;
    Input_Pin[5] =  4;
  }
  else if (Hardware_Config == 1)
  {
    DEBUG_PRINTLN("Config V2");
    Input_Pin[0] = 16;
    Input_Pin[1] = 17;
    Input_Pin[2] = 14;
    Input_Pin[3] = 27;
    Input_Pin[4] = 32;
    Input_Pin[5] = 33;
  }

  pinMode(WifiPin, INPUT_PULLUP);
  pinMode(Input_Pin[1], INPUT_PULLUP); 
  pinMode(Input_Pin[2], INPUT_PULLUP);    
  pinMode(Input_Pin[3], INPUT_PULLUP);    
  pinMode(Input_Pin[4], INPUT_PULLUP); 
  pinMode(Input_Pin[5], INPUT_PULLUP); 
  
  SDCardInit();
  LoadFiles();

  if (!digitalRead(WifiPin))
  {
    DEBUG_PRINT("AP (Zugangspunkt) einstellen...");
    WiFi.softAP(ssid, password);
    IPAddress Ip(192, 168, 1, 1);
    IPAddress NMask(255, 255, 255, 0);
    WiFi.softAPConfig(Ip, Ip, NMask);
    IPAddress IP = WiFi.softAPIP();
    DEBUG_PRINT("AP-IP-Adresse: ");
    DEBUG_PRINTLN(IP);
    server.begin();
  }
  else
  {
    DEBUG_PRINTLN("Kein AP-Normalmodus");  
  }
}


// ======== Loop =======================================
void loop()
{
  currentTime = millis();
  
  if (!digitalRead(WifiPin))
  {     
    Webpage();
  }

  // iBus Kanäle einlesen – nur Flag setzen, SBUS_OK noch NICHT setzen
  {
    bool got_frame = false;
    for (int i = 0; i < 15; i++) {
      uint16_t val = ibus.getChannel(i);
      if (val >= 980 && val <= 2020) {
        ibus_ch[i] = val;
        got_frame = true;
      }
    }
    if (got_frame) {
      ibus_frame_received = true;
      einkanalFunction();
    }
  }

  if (ibus_frame_received && currentTime > 5000)
  {
    SBUS_OK = true;
  }

  Config();
  I2SAudio.FillBuffer();

  // Debug nur alle 2 Sekunden ausgeben – verhindert seriellen Overflow
  static unsigned long lastDebugTime = 0;
  if (currentTime - lastDebugTime > 2000)
  {
    lastDebugTime = currentTime;
    if (!Source_Start_Sound_OK[0] || !Source_Start_Sound_OK[1] ||
        !Source_Start_Sound_OK[2] || !Source_Start_Sound_OK[3] ||
        !Source_Start_Sound_OK[4])
    {
      DEBUG_PRINT("Signal OK S1:");DEBUG_PRINT(Source_Start_Sound_OK[0]);
      DEBUG_PRINT(" S2:");DEBUG_PRINT(Source_Start_Sound_OK[1]);
      DEBUG_PRINT(" S3:");DEBUG_PRINT(Source_Start_Sound_OK[2]);
      DEBUG_PRINT(" S4:");DEBUG_PRINT(Source_Start_Sound_OK[3]);
      DEBUG_PRINT(" S5:");DEBUG_PRINTLN(Source_Start_Sound_OK[4]);
    }
  }

  if (currentTime > 5000)
  {
    ebenenFunction();

    // Sound 1-8
    for (int s = 1; s <= 8; s++)
    {
      // Zeiger-Array auf die Sound-Objekte
      XT_Wav_Class* snd = nullptr;
      switch(s) {
        case 1: snd = &Sound1; break;
        case 2: snd = &Sound2; break;
        case 3: snd = &Sound3; break;
        case 4: snd = &Sound4; break;
        case 5: snd = &Sound5; break;
        case 6: snd = &Sound6; break;
        case 7: snd = &Sound7; break;
        case 8: snd = &Sound8; break;
      }
      if (!snd) continue;

      if (Sound_on[s] || Sound_on_web[s])
      {
        if (!Sound_play[s])
        {
          Sound_play[s] = true;
          snd->LoadWavFile();
          snd->Volume = Volumen_Sound[s];
          snd->RepeatForever = bitRead(RepeatForever, s);
          I2SAudio.Play(snd);
          Sound_on_web[s] = false;
        }
      }
      else
      {
        snd->RepeatForever = false;
        if (!snd->Playing && Sound_play[s])
        {
          snd->UnLoadWavFile();
          Sound_play[s] = false;
        }
      }
    }

    // Motor Toggle-Logik
    if (Sound_on[0] == true && !Sound_on_Motor_state && engine_on_toogle) {
      Sound_on_Motor = !Sound_on_Motor;
      Sound_on_Motor_state = true; 
    }
    else if (Sound_on[0] == false && Sound_on_Motor_state && engine_on_toogle) {
      Sound_on_Motor_state = false; 
    }
    else if (!engine_on_toogle) {
      Sound_on_Motor = Sound_on[0];
    }

    // Motor ON/OFF
    if (((Sound_on_Motor || Sound_on_web[0]) && !engine_break && !Sound_play[0]) ||
        (throttle > 0 && engine_break && !Sound_play[0]) ||
        (throttle > 0 && Sound_play[0]))
    {
      Sound_play[0] = true;
      shutdown_timer = millis();
    }
    if (!Sound_on_Motor && !Sound_on_web[0])
    {
      Sound_play[0] = false;
      engine_break = false;
    }
    if ((millis() - shutdown_timer) > (shutdowndelay * 1000UL) && Sound_play[0] && (shutdowndelay > 0))
    {
      Sound_play[0] = false;
      engine_break = true;
    }

    // Motor Schrittkette
    switch (engine_State) {
      case OFF:
        if (Sound_play[0])
        {
          Sound_start.Volume = Volumen_Sound[0];
          I2SAudio.Play(&Sound_start);
          engine_State = STARTING;
        }
        break;
      case STARTING:
        if (!Sound_start.Playing)
        {
          throttle = 0;
          last_throttle = 0;
          Sound_loop.RepeatForever = true;
          Sound_loop.Volume = Volumen_Sound[0];
          I2SAudio.Play(&Sound_loop);
          engine_State = RUNNING;
        }
        break;
      case RUNNING:
        if (!Sound_play[0])
        {
          throttle = 0;
          if (last_throttle == 0)
          {
            Sound_loop.RepeatForever = false;
            I2SAudio.StopAllSounds();
            engine_State = STOPPING;
          }
        }
        break;
      case STOPPING:
        if (!Sound_loop.Playing)
        {
          Sound_loop.RepeatForever = false;
          Sound_shut.Volume = Volumen_Sound[0];
          I2SAudio.Play(&Sound_shut);
          engine_State = OFF;
        }
        break;
    }

    throttle = ramp_throttle(throttle);
    Sound_loop.Speed = floatMap(throttle, 0, 100, Min_Speed_Sound_0, Max_Speed_Sound_0) / 100;
  }
}

//------------------------------------------------------------------------------------------------------------------------

// ======== Config (Input-Auswertung) =======================================
void Config() {
  int duration;
  for (int x = 0; x <= 8; x++)
  {
    Source_Start_Sound_OK[x] = false;
    if (Source_Start_Sound[x] < 20)  // iBus Kanal Low
    {
      if (SBUS_OK)
      {
        Source_Start_Sound_OK[x] = true;
        Sound_on[x] = (ibus_ch[Source_Start_Sound[x]] < 1300);
      }
    }
    else if (Source_Start_Sound[x] < 40)  // iBus Kanal High
    {
      if (SBUS_OK)
      {
        Source_Start_Sound_OK[x] = true;
        Sound_on[x] = (ibus_ch[Source_Start_Sound[x]-20] > 1700);
      }
    }
    else if (Source_Start_Sound[x] < 50)  // PWM Pin L
    {
      switch (Source_Start_Sound[x]-40) {
        case 0: attachInterrupt(digitalPinToInterrupt(Input_Pin[0]), &PWM_UP_0, RISING); break;
        case 1: attachInterrupt(digitalPinToInterrupt(Input_Pin[1]), &PWM_UP_1, RISING); break;
        case 2: attachInterrupt(digitalPinToInterrupt(Input_Pin[2]), &PWM_UP_2, RISING); break;
        case 3: attachInterrupt(digitalPinToInterrupt(Input_Pin[3]), &PWM_UP_3, RISING); break;
        case 4: attachInterrupt(digitalPinToInterrupt(Input_Pin[4]), &PWM_UP_4, RISING); break;
        case 5: attachInterrupt(digitalPinToInterrupt(Input_Pin[5]), &PWM_UP_5, RISING); break;
      }
      sei();
      duration = PWM_pulse_width[Source_Start_Sound[x]-40];
      if (duration < 2600)
      {
        Source_Start_Sound_OK[x] = true;
        Sound_on[x] = (duration < 1250);
      }
    }
    else if (Source_Start_Sound[x] < 60)  // PWM Pin H
    {
      switch (Source_Start_Sound[x]-50) {
        case 0: attachInterrupt(digitalPinToInterrupt(Input_Pin[0]), &PWM_UP_0, RISING); break;
        case 1: attachInterrupt(digitalPinToInterrupt(Input_Pin[1]), &PWM_UP_1, RISING); break;
        case 2: attachInterrupt(digitalPinToInterrupt(Input_Pin[2]), &PWM_UP_2, RISING); break;
        case 3: attachInterrupt(digitalPinToInterrupt(Input_Pin[3]), &PWM_UP_3, RISING); break;
        case 4: attachInterrupt(digitalPinToInterrupt(Input_Pin[4]), &PWM_UP_4, RISING); break;
        case 5: attachInterrupt(digitalPinToInterrupt(Input_Pin[5]), &PWM_UP_5, RISING); break;
      }
      sei();
      duration = PWM_pulse_width[Source_Start_Sound[x]-50];
      if (duration < 2600)
      {
        Source_Start_Sound_OK[x] = true;
        Sound_on[x] = (duration > 1750);
      }
    }
    else if (Source_Start_Sound[x] < 70)  // Pin Input
    {
      Source_Start_Sound_OK[x] = true;
      Sound_on[x] = !digitalRead(Input_Pin[Source_Start_Sound[x]-60]);
    }
    else if (Source_Start_Sound[x] < 80)  // Einkanal
    {
      if (SBUS_OK)
      {
        Source_Start_Sound_OK[x] = true;
        Sound_on[x] = bitRead(einkanal_Data, (Source_Start_Sound[x]-70));
      }
    }
    else if (Source_Start_Sound[x] < 110)  // Ebenen Umschaltung
    {
      Sound_on[x] = ((Source_Start_Sound[x]-80) == ebenenkanal_Data);
    }
    else if (Source_Start_Sound[x] < 201)  // Dauerbetrieb
    {
      Sound_on[x] = true;
    }
    else
    {
      Sound_on[x] = false;
    }
  }

  // Throttle
  if (Source_Speed_Sound_0 < 20)
  {
    throttle = map(ibus_ch[Source_Speed_Sound_0], 1000, 2000, 0, 100);
  }
  else
  {
    switch (Source_Speed_Sound_0-20) {
      case 0: attachInterrupt(digitalPinToInterrupt(Input_Pin[0]), &PWM_UP_0, RISING); break;
      case 1: attachInterrupt(digitalPinToInterrupt(Input_Pin[1]), &PWM_UP_1, RISING); break;
      case 2: attachInterrupt(digitalPinToInterrupt(Input_Pin[2]), &PWM_UP_2, RISING); break;
      case 3: attachInterrupt(digitalPinToInterrupt(Input_Pin[3]), &PWM_UP_3, RISING); break;
      case 4: attachInterrupt(digitalPinToInterrupt(Input_Pin[4]), &PWM_UP_4, RISING); break;
      case 5: attachInterrupt(digitalPinToInterrupt(Input_Pin[5]), &PWM_UP_5, RISING); break;
    }
    sei();
    duration = PWM_pulse_width[Source_Speed_Sound_0-20];
    throttle = map(duration, 1000, 2000, 0, 100);
  }

  if (throttle_mode)
  {
    if (throttle > 50 + throttle_dead_band)
      throttle = map(throttle, 50 + throttle_dead_band, 100, 0, 100);
    else if (throttle < 50 - throttle_dead_band)
      throttle = map(throttle, 50 - throttle_dead_band, 0, 0, 100);
    else
      throttle = 0;
  }
  else
  {
    if (throttle > throttle_dead_band)
      throttle = map(throttle, throttle_dead_band, 100, 0, 100);
    else
      throttle = 0;
  }
}

// ======== Float Map =======================================
float floatMap(float x, float in_min, float in_max, float out_min, float out_max)
{
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// ======== SD Card Init =======================================
void SDCardInit()
{
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  if (!SD.begin(SD_CS))
  {
    DEBUG_PRINTLN("Fehler beim Lesen der SD-Karte!");
  }
}

// ======== LoadFiles =======================================
void LoadFiles()
{
  Sound_loop.LoadWavFile();
  Sound_shut.LoadWavFile();
  Sound_start.LoadWavFile();
}

// ======== Rampe Throttle =======================================
float ramp_throttle(float throttle_new)
{
  unsigned long RampTime = currentTime - previousTime_ramp;
  previousTime_ramp = currentTime;
  float throttle_ramp_now = (throttle_ramp / 1000.0f) * RampTime;
  if (throttle_new > last_throttle)
  {
    if (last_throttle + throttle_ramp_now < throttle_new)
      throttle_new = last_throttle + throttle_ramp_now;
  }
  else
  {
    if (last_throttle - throttle_ramp_now > throttle_new)
      throttle_new = last_throttle - throttle_ramp_now;
  }
  last_throttle = throttle_new;
  return throttle_new;
}

// ======== Einkanal =======================================
void einkanalFunction() {
  einkanal_Data = ibus_ch[sbus_channel_einkanal];
  if (sbus_channel_einkanal_mode == true) {
    if (einkanal_Data < 1000) einkanal_Data = 1000;
    if (einkanal_Data > 2000) einkanal_Data = 2000;
    einkanal_Data = einkanal_Data - 1000;
    einkanal_Data = (einkanal_Data * 10);
    einkanal_Data = einkanal_Data + 20;
    einkanal_Data = einkanal_Data / 8;
    einkanal_Data = einkanal_Data / 8;
  } else {
    einkanal_Data = (einkanal_Data - 1000) / 125;
  }
}

// ======== EbenenUmschaltung =======================================
void ebenenFunction() {
  Source_Ebenen_Um_Kanal_wert = 1;
  Source_Ebenen_Kanal_wert = 0;

  if (Source_Ebenen_Um_Kanal < 20)
    Source_Ebenen_Um_Kanal_wert = map(ibus_ch[Source_Ebenen_Um_Kanal], 1000, 2000, 0, 100);
  else if (Source_Ebenen_Um_Kanal < 30) {
    switch (Source_Ebenen_Um_Kanal-20) {
      case 0: attachInterrupt(digitalPinToInterrupt(Input_Pin[0]), &PWM_UP_0, RISING); break;
      case 1: attachInterrupt(digitalPinToInterrupt(Input_Pin[1]), &PWM_UP_1, RISING); break;
      case 2: attachInterrupt(digitalPinToInterrupt(Input_Pin[2]), &PWM_UP_2, RISING); break;
      case 3: attachInterrupt(digitalPinToInterrupt(Input_Pin[3]), &PWM_UP_3, RISING); break;
      case 4: attachInterrupt(digitalPinToInterrupt(Input_Pin[4]), &PWM_UP_4, RISING); break;
      case 5: attachInterrupt(digitalPinToInterrupt(Input_Pin[5]), &PWM_UP_5, RISING); break;
    }
    sei();
    Source_Ebenen_Um_Kanal_wert = map(PWM_pulse_width[Source_Ebenen_Um_Kanal], 938, 2063, 0, 100);
  }

  if (Source_Ebenen_Kanal < 20)
    Source_Ebenen_Kanal_wert = map(ibus_ch[Source_Ebenen_Kanal], 1000, 2000, 0, 100);
  else if (Source_Ebenen_Kanal < 30) {
    switch (Source_Ebenen_Kanal-20) {
      case 0: attachInterrupt(digitalPinToInterrupt(Input_Pin[0]), &PWM_UP_0, RISING); break;
      case 1: attachInterrupt(digitalPinToInterrupt(Input_Pin[1]), &PWM_UP_1, RISING); break;
      case 2: attachInterrupt(digitalPinToInterrupt(Input_Pin[2]), &PWM_UP_2, RISING); break;
      case 3: attachInterrupt(digitalPinToInterrupt(Input_Pin[3]), &PWM_UP_3, RISING); break;
      case 4: attachInterrupt(digitalPinToInterrupt(Input_Pin[4]), &PWM_UP_4, RISING); break;
      case 5: attachInterrupt(digitalPinToInterrupt(Input_Pin[5]), &PWM_UP_5, RISING); break;
    }
    sei();
    Source_Ebenen_Kanal_wert = map(PWM_pulse_width[Source_Ebenen_Kanal], 938, 2063, 0, 100);
  }

  Source_Ebenen_Um_Kanal_wert = Source_Ebenen_Um_Kanal_wert / 33;

  if      (Source_Ebenen_Kanal_wert < 6)   ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 0;
  else if (Source_Ebenen_Kanal_wert < 19)  ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 1;
  else if (Source_Ebenen_Kanal_wert < 31)  ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 2;
  else if (Source_Ebenen_Kanal_wert < 44)  ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 3;
  else if (Source_Ebenen_Kanal_wert < 56)  ebenenkanal_Data = 99;
  else if (Source_Ebenen_Kanal_wert < 69)  ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 4;
  else if (Source_Ebenen_Kanal_wert < 81)  ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 5;
  else if (Source_Ebenen_Kanal_wert < 94)  ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 6;
  else if (Source_Ebenen_Kanal_wert < 106) ebenenkanal_Data = (Source_Ebenen_Um_Kanal_wert * 8) + 7;
}

// ======== Werkseinstellungen =======================================
void Reset_all() {
  for (int i = 0; i < 9; i++) Source_Start_Sound[i] = 999;
  Source_Speed_Sound_0 = 999;
  Min_Speed_Sound_0 = 100;
  Max_Speed_Sound_0 = 300;
  for (int i = 0; i < 9; i++) Volumen_Sound[i] = 100;
  RepeatForever = 0;
  shutdowndelay = 0;
  engine_on_toogle = 0;
  sbus_channel_einkanal = 999;
  Source_Ebenen_Um_Kanal = 999;
  Source_Ebenen_Kanal = 999;
  throttle_ramp = 20;
  throttle_dead_band = 10;
}

// ======== Voreinstellungen SBUS =======================================
void set_sbus() {
  Source_Start_Sound[0] = 10;
  Source_Start_Sound[1] = 11;
  Source_Start_Sound[2] = 12;
  Source_Start_Sound[3] = 13;
  Source_Start_Sound[4] = 14;
  for (int i = 5; i < 9; i++) Source_Start_Sound[i] = 999;
  Source_Speed_Sound_0 = 1;
  Min_Speed_Sound_0 = 100;
  Max_Speed_Sound_0 = 300;
  for (int i = 0; i < 9; i++) Volumen_Sound[i] = 100;
  RepeatForever = 0;
  shutdowndelay = 0;
  engine_on_toogle = 0;
  sbus_channel_einkanal = 999;
  Source_Ebenen_Um_Kanal = 999;
  Source_Ebenen_Kanal = 999;
  throttle_ramp = 20;
  throttle_dead_band = 10;
}

// ======== Voreinstellungen PWM =======================================
void set_pwm() {
  Source_Start_Sound[0] = 41;
  Source_Start_Sound[1] = 42;
  Source_Start_Sound[2] = 43;
  Source_Start_Sound[3] = 44;
  Source_Start_Sound[4] = 45;
  for (int i = 5; i < 9; i++) Source_Start_Sound[i] = 999;
  Source_Speed_Sound_0 = 20;
  Min_Speed_Sound_0 = 100;
  Max_Speed_Sound_0 = 300;
  for (int i = 0; i < 9; i++) Volumen_Sound[i] = 100;
  RepeatForever = 0;
  shutdowndelay = 0;
  engine_on_toogle = 0;
  sbus_channel_einkanal = 999;
  Source_Ebenen_Um_Kanal = 999;
  Source_Ebenen_Kanal = 999;
  throttle_ramp = 20;
  throttle_dead_band = 10;
}

// ======== Voreinstellungen Pin =======================================
void set_pin() {
  Source_Start_Sound[0] = 61;
  Source_Start_Sound[1] = 62;
  Source_Start_Sound[2] = 63;
  Source_Start_Sound[3] = 64;
  for (int i = 4; i < 9; i++) Source_Start_Sound[i] = 999;
  Source_Speed_Sound_0 = 20;
  Min_Speed_Sound_0 = 100;
  Max_Speed_Sound_0 = 300;
  for (int i = 0; i < 9; i++) Volumen_Sound[i] = 100;
  RepeatForever = 0;
  shutdowndelay = 0;
  engine_on_toogle = 0;
  sbus_channel_einkanal = 999;
  Source_Ebenen_Um_Kanal = 999;
  Source_Ebenen_Kanal = 999;
  throttle_ramp = 20;
  throttle_dead_band = 10;
}

// ======== EEprom =======================================
void EEprom_Load() {
  Source_Speed_Sound_0        = EEPROM.readInt(adr_eprom_Source_Speed_Sound_0);
  Source_Start_Sound[0]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_0);
  Source_Start_Sound[1]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_1);
  Source_Start_Sound[2]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_2);
  Source_Start_Sound[3]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_3);
  Source_Start_Sound[4]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_4);
  Source_Start_Sound[5]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_5);
  Source_Start_Sound[6]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_6);
  Source_Start_Sound[7]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_7);
  Source_Start_Sound[8]       = EEPROM.readInt(adr_eprom_Source_Start_Sound_8);
  throttle_mode               = EEPROM.readInt(adr_eprom_Source_throttle_mode);
  Min_Speed_Sound_0           = EEPROM.readInt(adr_eprom_Min_Speed_Sound_0);
  Max_Speed_Sound_0           = EEPROM.readInt(adr_eprom_Max_Speed_Sound_0);
  Volumen_Sound[0]            = EEPROM.readInt(adr_eprom_Volumen_Sound_0);
  Volumen_Sound[1]            = EEPROM.readInt(adr_eprom_Volumen_Sound_1);
  Volumen_Sound[2]            = EEPROM.readInt(adr_eprom_Volumen_Sound_2);
  Volumen_Sound[3]            = EEPROM.readInt(adr_eprom_Volumen_Sound_3);
  Volumen_Sound[4]            = EEPROM.readInt(adr_eprom_Volumen_Sound_4);
  Volumen_Sound[5]            = EEPROM.readInt(adr_eprom_Volumen_Sound_5);
  Volumen_Sound[6]            = EEPROM.readInt(adr_eprom_Volumen_Sound_6);
  Volumen_Sound[7]            = EEPROM.readInt(adr_eprom_Volumen_Sound_7);
  Volumen_Sound[8]            = EEPROM.readInt(adr_eprom_Volumen_Sound_8);
  RepeatForever               = EEPROM.readInt(adr_eprom_RepeatForever);
  sbus_channel_einkanal       = EEPROM.readInt(adr_eprom_sbus_channel_einkanal);
  sbus_channel_einkanal_mode  = EEPROM.readInt(adr_eprom_sbus_channel_einkanal_mode);
  shutdowndelay               = EEPROM.readInt(adr_eprom_shutdowndelay);
  engine_on_toogle            = EEPROM.readInt(adr_eprom_engine_on_toogle);
  Source_Ebenen_Um_Kanal      = EEPROM.readInt(adr_eprom_Source_Ebenen_Um_Kanal);
  Source_Ebenen_Kanal         = EEPROM.readInt(adr_eprom_Source_Ebenen_Kanal);
  throttle_ramp               = EEPROM.readInt(adr_eprom_throttle_ramp);
  throttle_dead_band          = EEPROM.readInt(adr_eprom_throttle_dead_band);
  Hardware_Config             = EEPROM.readInt(adr_eprom_Hardware_Config);
  DEBUG_PRINTLN("EEPROM gelesen.");
}

void EEprom_Save() {
  EEPROM.writeInt(adr_eprom_Source_Speed_Sound_0, Source_Speed_Sound_0);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_0, Source_Start_Sound[0]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_1, Source_Start_Sound[1]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_2, Source_Start_Sound[2]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_3, Source_Start_Sound[3]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_4, Source_Start_Sound[4]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_5, Source_Start_Sound[5]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_6, Source_Start_Sound[6]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_7, Source_Start_Sound[7]);
  EEPROM.writeInt(adr_eprom_Source_Start_Sound_8, Source_Start_Sound[8]);
  EEPROM.writeInt(adr_eprom_Source_throttle_mode, throttle_mode);
  EEPROM.writeInt(adr_eprom_Min_Speed_Sound_0, Min_Speed_Sound_0);
  EEPROM.writeInt(adr_eprom_Max_Speed_Sound_0, Max_Speed_Sound_0);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_0, Volumen_Sound[0]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_1, Volumen_Sound[1]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_2, Volumen_Sound[2]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_3, Volumen_Sound[3]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_4, Volumen_Sound[4]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_5, Volumen_Sound[5]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_6, Volumen_Sound[6]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_7, Volumen_Sound[7]);
  EEPROM.writeInt(adr_eprom_Volumen_Sound_8, Volumen_Sound[8]);
  EEPROM.writeInt(adr_eprom_RepeatForever, RepeatForever);
  EEPROM.writeInt(adr_eprom_sbus_channel_einkanal, sbus_channel_einkanal);
  EEPROM.writeInt(adr_eprom_sbus_channel_einkanal_mode, sbus_channel_einkanal_mode);
  EEPROM.writeInt(adr_eprom_shutdowndelay, shutdowndelay);
  EEPROM.writeInt(adr_eprom_engine_on_toogle, engine_on_toogle);
  EEPROM.writeInt(adr_eprom_Source_Ebenen_Um_Kanal, Source_Ebenen_Um_Kanal);
  EEPROM.writeInt(adr_eprom_Source_Ebenen_Kanal, Source_Ebenen_Kanal);
  EEPROM.writeInt(adr_eprom_throttle_ramp, throttle_ramp);
  EEPROM.writeInt(adr_eprom_throttle_dead_band, throttle_dead_band);
  EEPROM.writeInt(adr_eprom_Hardware_Config, Hardware_Config);
  EEPROM.commit();
  DEBUG_PRINTLN("EEPROM gespeichert.");
}

// ======== Webseite =======================================

void Webpage()
{
  WiFiClient client = server.available();
  if (!client) return;

  currentTime = millis();
  previousTime = currentTime;
  DEBUG_PRINTLN("New Client.");
  String currentLine = "";

  // Puffer zu Beginn der Verbindung leeren
  header_len = 0;
  header_buf[0] = '\0';

  while (client.connected() && currentTime - previousTime <= timeoutTime) {
    currentTime = millis();
    if (client.available()) {
      char c = client.read();

      // In Puffer schreiben, Überlauf verhindern
      if (header_len < HEADER_BUF_SIZE - 1) {
        header_buf[header_len++] = c;
        header_buf[header_len]   = '\0';
      }

      if (c == '\n') {
        if (currentLine.length() == 0) {
          client.println("HTTP/1.1 200 OK");
          client.println("Content-type:text/html");
          client.println("Connection: close");
          client.println();

          // Helper-Lambda ersetzt header.indexOf durch strstr
          auto hdr = [&](const char* s) -> bool {
            return strstr(header_buf, s) != nullptr;
          };
          auto hdrVal = [&](const char* key) -> int {
            const char* p = strstr(header_buf, key);
            if (!p) return -1;
            p = strchr(p, '=');
            if (!p) return -1;
            return atoi(p + 1);
          };

          if (hdr("GET /?mode=true"))  { throttle_mode = true;  }
          if (hdr("GET /?mode=false")) { throttle_mode = false; }

          if (hdr("GET /Sound1/on")) Sound_on_web[1] = true;
          if (hdr("GET /Sound2/on")) Sound_on_web[2] = true;
          if (hdr("GET /Sound3/on")) Sound_on_web[3] = true;
          if (hdr("GET /Sound4/on")) Sound_on_web[4] = true;

          if (hdr("GET /save"))    EEprom_Save();
          if (hdr("GET /reset"))   Reset_all();
          if (hdr("GET /setsbus")) set_sbus();
          if (hdr("GET /setpwm"))  set_pwm();
          if (hdr("GET /setpin"))  set_pin();
          if (hdr("GET /next"))    Menu++;
          if (hdr("GET /back"))    Menu--;

          int v;
          if ((v = hdrVal("GET /?VolumenSound"))         >= 0) Volumen_Sound[Menu]      = v;
          if ((v = hdrVal("GET /?Drehzahlmin"))          >= 0) Min_Speed_Sound_0         = v;
          if ((v = hdrVal("GET /?Drehzahlmax"))          >= 0) Max_Speed_Sound_0         = v;
          if ((v = hdrVal("GET /?shutdowndelay"))        >= 0) shutdowndelay             = v;
          if ((v = hdrVal("GET /?MotorMODE"))            >= 0) throttle_mode             = v;
          if ((v = hdrVal("GET /?MotorOnToggle"))        >= 0) engine_on_toogle          = v;
          if ((v = hdrVal("GET /?SoundON"))              >= 0) Source_Start_Sound[Menu]  = v;
          if ((v = hdrVal("GET /?SoundSPEED"))           >= 0) Source_Speed_Sound_0      = v;
          if ((v = hdrVal("GET /?SbuschannelEinkanal"))  >= 0) sbus_channel_einkanal     = v;
          if ((v = hdrVal("GET /?KompatibilitaetsMode")) >= 0) sbus_channel_einkanal_mode= v;
          if ((v = hdrVal("GET /?EbenenUmschaltungKanal"))>= 0) Source_Ebenen_Um_Kanal  = v;
          if ((v = hdrVal("GET /?EbenenKanal"))          >= 0) Source_Ebenen_Kanal       = v;
          if ((v = hdrVal("GET /?ThrottleRamp"))         >= 0) throttle_ramp             = v;
          if ((v = hdrVal("GET /?ThrottleDeadBand"))     >= 0) throttle_dead_band        = v;
          if ((v = hdrVal("GET /?HardwareConfig"))       >= 0) Hardware_Config           = v;
          if (hdr("GET /?LoopMODE")) {
            v = hdrVal("GET /?LoopMODE");
            if (v >= 0) bitWrite(RepeatForever, Menu, v);
          }

          Menu = constrain(Menu, 0, 10);

          // HTML ausgeben
          client.println("<!DOCTYPE html><html>");
          client.println("<head><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">");
          client.println("<link rel=\"icon\" href=\"data:,\">");
          client.println("<style>html { font-family: Helvetica; display: inline-block; margin: 0px auto; text-align: center;}");
          client.println(".button { border: 4px solid black; color: white; padding: 10px 40px; width: 100%; border-radius: 10px;");
          client.println("text-decoration: none; font-size: 20px; margin: 2px; cursor: pointer;}");
          client.println(".slider { -webkit-appearance: none; width: 80%; height: 30px; background: #d3d3d3; outline: none; opacity: 0.7; -webkit-transition: .2s; transition: opacity .2s; }");
          client.println(".slider::-moz-range-thumb { width: 30px; height: 30px; background: #04AA6D; cursor: pointer; }");
          client.println(".buttonA {outline: none; cursor: pointer; padding: 14px; margin: 10px; width: 90%; font-family: Verdana, Helvetica, sans-serif; font-size: 20px; background-color: #2222; color: #111; border: 4px solid black; border-radius: 10px; text-align: center;}");
          client.println(".text1 {font-family: Verdana, Helvetica, sans-serif; font-size: 25px; color: #111; text-align: center; margin-top: 0px; margin-bottom: 0px; }");
          client.println(".text2 {font-family: Verdana, Helvetica, sans-serif; font-size: 20px; color: #111; text-align: center; margin-top: 0px; margin-bottom: 0px; }");
          client.println(".text3 {font-family: Verdana, Helvetica, sans-serif; font-size: 15px; color: #111; text-align: center; margin-top: 0px; margin-bottom: 0px; }");
          client.println(".center {text-align: center; } .left {text-align: left; } .right {text-align: right; }");
          client.println(".button1 {background-color: #4CAF50;}");
          client.println(".button2 {background-color: #ff0000;}");
          client.println(".button3 {background-color: #4CAF50; float: left; width: 45%;}");
          client.println(".button4 {background-color: #ff0000; float: right; width: 45%;}");
          client.println(".button5 {background-color: #ffe453; float: left; width: 45%;}");
          client.println(".button6 {background-color: #ffe453; float: center; width: 45%;}");
          client.println(".button7 {background-color: #ffe453; float: right; width: 45%;}");
          client.println(".disabled {opacity: 0.4; cursor: not-alloed;}");
          client.println(".textbox {font-size: 25px; text-align: center;}");
          client.println("</style></head>");
          client.println("<body>");
          client.println("<p class=\"text1\" ><b>ESP32 RC-Sound</b></p>");
          client.println("<p class=\"text3\" >Version : " + String(Version) + "</p>");

          switch (Menu) {
            case 0:
              client.println("<p class=\"text2\" ><b>Motor Einstellung</b></p>");
              client.println("<p><a href=\"/back\"><button class=\"button button3\">Back</button></a>");
              client.println("<a href=\"/next\"><button class=\"button button4\">Next</button></a></p>");
              client.println("<br /><br /><br /><br />");

              client.println("<p class=\"text2\" >Motor Mode</p>");
              client.println("<p><select id=\"MotorMODE\" class=\"buttonA\" onchange=\"setmotormode()\">");
              client.println("<option value=\"0\">Eine Richtung</option>");
              client.println("<option value=\"1\">Zwei Richtungen</option>");
              client.println("</select><br></p>");
              client.println("<script> function setmotormode() { var sel=document.getElementById('MotorMODE'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?MotorMODE='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('MotorMODE'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(throttle_mode) + "){s.options[i].selected=true;break;}} </script>");

              client.println("<p class=\"text2\" >Motor EIN Modus</p>");
              client.println("<p><select id=\"MotorOnToggle\" class=\"buttonA\" onchange=\"setmotorontoggle()\">");
              client.println("<option value=\"0\">Normal</option>");
              client.println("<option value=\"1\">Tippbetrieb</option>");
              client.println("</select><br></p>");
              client.println("<script> function setmotorontoggle() { var sel=document.getElementById('MotorOnToggle'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?MotorOnToggle='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('MotorOnToggle'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(engine_on_toogle) + "){s.options[i].selected=true;break;}} </script>");

              client.println("<p class=\"text2\" >Quelle Einschalten Motor</p>");
              client.println("<p><select id=\"SoundON\" class=\"buttonA\" onchange=\"setsoundon()\">");
              client.println("<optgroup label=\"SBUS Kanal Low\"><option value=\"0\">SBUS Kanal Low 01</option><option value=\"1\">SBUS Kanal Low 02</option><option value=\"2\">SBUS Kanal Low 03</option><option value=\"3\">SBUS Kanal Low 04</option><option value=\"4\">SBUS Kanal Low 05</option><option value=\"5\">SBUS Kanal Low 06</option><option value=\"6\">SBUS Kanal Low 07</option><option value=\"7\">SBUS Kanal Low 08</option><option value=\"8\">SBUS Kanal Low 09</option><option value=\"9\">SBUS Kanal Low 10</option><option value=\"10\">SBUS Kanal Low 11</option><option value=\"11\">SBUS Kanal Low 12</option><option value=\"12\">SBUS Kanal Low 13</option><option value=\"13\">SBUS Kanal Low 14</option><option value=\"14\">SBUS Kanal Low 15</option><option value=\"15\">SBUS Kanal Low 16</option></optgroup>");
              client.println("<optgroup label=\"SBUS Kanal High\"><option value=\"20\">SBUS Kanal High 01</option><option value=\"21\">SBUS Kanal High 02</option><option value=\"22\">SBUS Kanal High 03</option><option value=\"23\">SBUS Kanal High 04</option><option value=\"24\">SBUS Kanal High 05</option><option value=\"25\">SBUS Kanal High 06</option><option value=\"26\">SBUS Kanal High 07</option><option value=\"27\">SBUS Kanal High 08</option><option value=\"28\">SBUS Kanal High 09</option><option value=\"29\">SBUS Kanal High 10</option><option value=\"30\">SBUS Kanal High 11</option><option value=\"31\">SBUS Kanal High 12</option><option value=\"32\">SBUS Kanal High 13</option><option value=\"33\">SBUS Kanal High 14</option><option value=\"34\">SBUS Kanal High 15</option><option value=\"35\">SBUS Kanal High 16</option></optgroup>");
              client.println("<optgroup label=\"PWM Pin Low\"><option value=\"40\">PWM Pin Low 01</option><option value=\"41\">PWM Pin Low 02</option><option value=\"42\">PWM Pin Low 03</option><option value=\"43\">PWM Pin Low 04</option><option value=\"44\">PWM Pin Low 05</option><option value=\"45\">PWM Pin Low 06</option></optgroup>");
              client.println("<optgroup label=\"PWM Pin High\"><option value=\"50\">PWM Pin High 01</option><option value=\"51\">PWM Pin High 02</option><option value=\"52\">PWM Pin High 03</option><option value=\"53\">PWM Pin High 04</option><option value=\"54\">PWM Pin High 05</option><option value=\"55\">PWM Pin High 06</option></optgroup>");
              client.println("<optgroup label=\"Eingang Pin\"><option value=\"60\">Eingang Pin 01</option><option value=\"61\">Eingang Pin 02</option><option value=\"62\">Eingang Pin 03</option><option value=\"63\">Eingang Pin 04</option><option value=\"64\">Eingang Pin 05</option><option value=\"65\">Eingang Pin 06</option></optgroup>");
              client.println("<optgroup label=\"Einkanal\"><option value=\"70\">Einkanal 01</option><option value=\"71\">Einkanal 02</option><option value=\"72\">Einkanal 03</option><option value=\"73\">Einkanal 04</option><option value=\"74\">Einkanal 05</option><option value=\"75\">Einkanal 06</option><option value=\"76\">Einkanal 07</option><option value=\"77\">Einkanal 08</option></optgroup>");
              client.println("<optgroup label=\"Optionen\"><option value=\"200\">Dauerbetrieb an</option><option value=\"999\">Deaktiviert</option></optgroup>");
              client.println("</select><br></p>");

              client.println("<p class=\"text2\" >Quelle Motorspeed Motor</p>");
              client.println("<p><select id=\"SoundSPEED\" class=\"buttonA\" onchange=\"setsoundspeed()\">");
              client.println("<optgroup label=\"SBUS Kanal\"><option value=\"0\">SBUS Kanal 01</option><option value=\"1\">SBUS Kanal 02</option><option value=\"2\">SBUS Kanal 03</option><option value=\"3\">SBUS Kanal 04</option><option value=\"4\">SBUS Kanal 05</option><option value=\"5\">SBUS Kanal 06</option><option value=\"6\">SBUS Kanal 07</option><option value=\"7\">SBUS Kanal 08</option><option value=\"8\">SBUS Kanal 09</option><option value=\"9\">SBUS Kanal 10</option><option value=\"10\">SBUS Kanal 11</option><option value=\"11\">SBUS Kanal 12</option><option value=\"12\">SBUS Kanal 13</option><option value=\"13\">SBUS Kanal 14</option><option value=\"14\">SBUS Kanal 15</option><option value=\"15\">SBUS Kanal 16</option></optgroup>");
              client.println("<optgroup label=\"PWM Pin\"><option value=\"20\">PWM Pin 01</option><option value=\"21\">PWM Pin 02</option><option value=\"22\">PWM Pin 03</option><option value=\"23\">PWM Pin 04</option><option value=\"24\">PWM Pin 05</option><option value=\"25\">PWM Pin 06</option></optgroup>");
              client.println("<optgroup label=\"Optionen\"><option value=\"999\">Deaktiviert</option></optgroup>");
              client.println("</select><br></p>");
              client.println("<script> function setsoundspeed() { var sel=document.getElementById('SoundSPEED'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?SoundSPEED='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('SoundSPEED'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(Source_Speed_Sound_0) + "){s.options[i].selected=true;break;}} </script>");

              client.println("<p class=\"text2\">Volumen : <span id=\"textVolumenSound\">" + String(Volumen_Sound[Menu]) + "</span></p>");
              client.println("<p><input type=\"range\" min=\"0\" max=\"200\" step=\"5\" class=\"slider\" id=\"VolumenSound\" onchange=\"setVolumenSound(this.value)\" value=\"" + String(Volumen_Sound[Menu]) + "\" /></p>");
              client.println("<p class=\"text2\">Drehzahl min : <span id=\"textDrehzahlmin\">" + String(Min_Speed_Sound_0) + " %</span></p>");
              client.println("<p><input type=\"range\" min=\"0\" max=\"200\" step=\"5\" class=\"slider\" id=\"Drehzahlmin\" onchange=\"setDrehzahlmin(this.value)\" value=\"" + String(Min_Speed_Sound_0) + "\" /></p>");
              client.println("<p class=\"text2\">Drehzahl max : <span id=\"textDrehzahlmax\">" + String(Max_Speed_Sound_0) + " %</span></p>");
              client.println("<p><input type=\"range\" min=\"100\" max=\"600\" step=\"5\" class=\"slider\" id=\"Drehzahlmax\" onchange=\"setDrehzahlmax(this.value)\" value=\"" + String(Max_Speed_Sound_0) + "\" /></p>");
              client.println("<p class=\"text2\">Motor aus Standgas in : <span id=\"textshutdowndelay\">" + String(shutdowndelay) + " s</span></p>");
              client.println("<p><input type=\"range\" min=\"0\" max=\"60\" step=\"2\" class=\"slider\" id=\"shutdowndelaySlider\" onchange=\"setshutdowndelay(this.value)\" value=\"" + String(shutdowndelay) + "\" /></p>");
              client.println("<p class=\"text2\">Motor Rampe in : <span id=\"textthrottle_ramp\">" + String(throttle_ramp) + " %/s</span></p>");
              client.println("<p><input type=\"range\" min=\"0\" max=\"50\" step=\"2\" class=\"slider\" id=\"throttle_rampSlider\" onchange=\"setthrottle_ramp(this.value)\" value=\"" + String(throttle_ramp) + "\" /></p>");
              client.println("<p class=\"text2\">Standgas Totband in : <span id=\"textthrottle_dead_band\">" + String(throttle_dead_band) + " %</span></p>");
              client.println("<p><input type=\"range\" min=\"0\" max=\"50\" step=\"2\" class=\"slider\" id=\"throttle_dead_bandSlider\" onchange=\"setthrottle_dead_band(this.value)\" value=\"" + String(throttle_dead_band) + "\" /></p>");

              client.println("<p><a href=\"/save\"><button class=\"button button2\">Save</button></a></p>");
              client.println("<br /><br />");
              client.println("<p class=\"text2\" >Voreinstellungen</p><br />");
              client.println("<p><a href=\"/setsbus\"><button class=\"button button2\">SBUS</button></a></p><br />");
              client.println("<p><a href=\"/setpwm\"><button class=\"button button2\">PWM</button></a></p><br />");
              client.println("<p><a href=\"/setpin\"><button class=\"button button2\">PIN</button></a></p><br />");
              client.println("<p><a href=\"/reset\"><button class=\"button button2\">Werkseinstellung</button></a></p>");
              break;

            case 1: case 2: case 3: case 4:
            case 5: case 6: case 7: case 8:
              client.println("<p class=\"text2\" ><b>Sound " + String(Menu) + " Einstellung</b></p>");
              client.println("<p><a href=\"/back\"><button class=\"button button3\">Back</button></a>");
              client.println("<a href=\"/next\"><button class=\"button button4\">Next</button></a></p>");
              client.println("<br /><br /><br /><br />");
              client.println("<p class=\"text2\" >Quelle Einschalten Sound</p>");
              client.println("<p><select id=\"SoundON\" class=\"buttonA\" onchange=\"setsoundon()\">");
              client.println("<optgroup label=\"SBUS Kanal Low\"><option value=\"0\">SBUS Kanal Low 01</option><option value=\"1\">SBUS Kanal Low 02</option><option value=\"2\">SBUS Kanal Low 03</option><option value=\"3\">SBUS Kanal Low 04</option><option value=\"4\">SBUS Kanal Low 05</option><option value=\"5\">SBUS Kanal Low 06</option><option value=\"6\">SBUS Kanal Low 07</option><option value=\"7\">SBUS Kanal Low 08</option><option value=\"8\">SBUS Kanal Low 09</option><option value=\"9\">SBUS Kanal Low 10</option><option value=\"10\">SBUS Kanal Low 11</option><option value=\"11\">SBUS Kanal Low 12</option><option value=\"12\">SBUS Kanal Low 13</option><option value=\"13\">SBUS Kanal Low 14</option><option value=\"14\">SBUS Kanal Low 15</option><option value=\"15\">SBUS Kanal Low 16</option></optgroup>");
              client.println("<optgroup label=\"SBUS Kanal High\"><option value=\"20\">SBUS Kanal High 01</option><option value=\"21\">SBUS Kanal High 02</option><option value=\"22\">SBUS Kanal High 03</option><option value=\"23\">SBUS Kanal High 04</option><option value=\"24\">SBUS Kanal High 05</option><option value=\"25\">SBUS Kanal High 06</option><option value=\"26\">SBUS Kanal High 07</option><option value=\"27\">SBUS Kanal High 08</option><option value=\"28\">SBUS Kanal High 09</option><option value=\"29\">SBUS Kanal High 10</option><option value=\"30\">SBUS Kanal High 11</option><option value=\"31\">SBUS Kanal High 12</option><option value=\"32\">SBUS Kanal High 13</option><option value=\"33\">SBUS Kanal High 14</option><option value=\"34\">SBUS Kanal High 15</option><option value=\"35\">SBUS Kanal High 16</option></optgroup>");
              client.println("<optgroup label=\"PWM Pin Low\"><option value=\"40\">PWM Pin Low 01</option><option value=\"41\">PWM Pin Low 02</option><option value=\"42\">PWM Pin Low 03</option><option value=\"43\">PWM Pin Low 04</option><option value=\"44\">PWM Pin Low 05</option><option value=\"45\">PWM Pin Low 06</option></optgroup>");
              client.println("<optgroup label=\"PWM Pin High\"><option value=\"50\">PWM Pin High 01</option><option value=\"51\">PWM Pin High 02</option><option value=\"52\">PWM Pin High 03</option><option value=\"53\">PWM Pin High 04</option><option value=\"54\">PWM Pin High 05</option><option value=\"55\">PWM Pin High 06</option></optgroup>");
              client.println("<optgroup label=\"Eingang Pin\"><option value=\"60\">Eingang Pin 01</option><option value=\"61\">Eingang Pin 02</option><option value=\"62\">Eingang Pin 03</option><option value=\"63\">Eingang Pin 04</option><option value=\"64\">Eingang Pin 05</option><option value=\"65\">Eingang Pin 06</option></optgroup>");
              client.println("<optgroup label=\"Einkanal\"><option value=\"70\">Einkanal 01</option><option value=\"71\">Einkanal 02</option><option value=\"72\">Einkanal 03</option><option value=\"73\">Einkanal 04</option><option value=\"74\">Einkanal 05</option><option value=\"75\">Einkanal 06</option><option value=\"76\">Einkanal 07</option><option value=\"77\">Einkanal 08</option></optgroup>");
              client.println("<optgroup label=\"Ebenen Umschaltung\"><option value=\"80\">Ebene 01 Kanal 01</option><option value=\"81\">Ebene 01 Kanal 02</option><option value=\"82\">Ebene 01 Kanal 03</option><option value=\"83\">Ebene 01 Kanal 04</option><option value=\"84\">Ebene 01 Kanal 05</option><option value=\"85\">Ebene 01 Kanal 06</option><option value=\"86\">Ebene 01 Kanal 07</option><option value=\"87\">Ebene 01 Kanal 08</option><option value=\"88\">Ebene 02 Kanal 01</option><option value=\"89\">Ebene 02 Kanal 02</option><option value=\"90\">Ebene 02 Kanal 03</option><option value=\"91\">Ebene 02 Kanal 04</option><option value=\"92\">Ebene 02 Kanal 05</option><option value=\"93\">Ebene 02 Kanal 06</option><option value=\"94\">Ebene 02 Kanal 07</option><option value=\"95\">Ebene 02 Kanal 08</option><option value=\"96\">Ebene 03 Kanal 01</option><option value=\"97\">Ebene 03 Kanal 02</option><option value=\"98\">Ebene 03 Kanal 03</option><option value=\"99\">Ebene 03 Kanal 04</option><option value=\"100\">Ebene 03 Kanal 05</option><option value=\"101\">Ebene 03 Kanal 06</option><option value=\"102\">Ebene 03 Kanal 07</option><option value=\"103\">Ebene 03 Kanal 08</option></optgroup>");
              client.println("<optgroup label=\"Optionen\"><option value=\"200\">Dauerbetrieb an</option><option value=\"999\">Deaktiviert</option></optgroup>");
              client.println("</select><br></p>");

              client.println("<p class=\"text2\">Volumen : <span id=\"textVolumenSound\">" + String(Volumen_Sound[Menu]) + "</span></p>");
              client.println("<p><input type=\"range\" min=\"0\" max=\"200\" step=\"5\" class=\"slider\" id=\"VolumenSound\" onchange=\"setVolumenSound(this.value)\" value=\"" + String(Volumen_Sound[Menu]) + "\" /></p>");
              client.println("<p class=\"text2\" >Wiedergabe Sound</p>");
              client.println("<p><select id=\"LoopMODE\" class=\"buttonA\" onchange=\"setloopmode()\">");
              client.println("<option value=\"0\">Normal</option><option value=\"1\">Loop</option>");
              client.println("</select><br></p>");
              client.println("<script> function setloopmode() { var sel=document.getElementById('LoopMODE'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?LoopMODE='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('LoopMODE'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(bitRead(RepeatForever,Menu)) + "){s.options[i].selected=true;break;}} </script>");
              client.println("<p><a href=\"/save\"><button class=\"button button2\">Save</button></a></p>");
              break;

            case 9:
              client.println("<p class=\"text2\" ><b>Einstellung</b></p>");
              client.println("<p><a href=\"/back\"><button class=\"button button3\">Back</button></a>");
              client.println("<a href=\"/next\"><button class=\"button button4\">Next</button></a></p>");
              client.println("<br /><br /><br /><br />");
              client.println("<p class=\"text2\" >Einkanal Kanal</p>");
              client.println("<p><select id=\"SbuschannelEinkanal\" class=\"buttonA\" onchange=\"setsbuschanneleinkanal()\">");
              client.println("<optgroup label=\"SBUS Kanal\"><option value=\"0\">SBUS Kanal 01</option><option value=\"1\">SBUS Kanal 02</option><option value=\"2\">SBUS Kanal 03</option><option value=\"3\">SBUS Kanal 04</option><option value=\"4\">SBUS Kanal 05</option><option value=\"5\">SBUS Kanal 06</option><option value=\"6\">SBUS Kanal 07</option><option value=\"7\">SBUS Kanal 08</option><option value=\"8\">SBUS Kanal 09</option><option value=\"9\">SBUS Kanal 10</option><option value=\"10\">SBUS Kanal 11</option><option value=\"11\">SBUS Kanal 12</option><option value=\"12\">SBUS Kanal 13</option><option value=\"13\">SBUS Kanal 14</option><option value=\"14\">SBUS Kanal 15</option><option value=\"15\">SBUS Kanal 16</option></optgroup>");
              client.println("<optgroup label=\"Optionen\"><option value=\"999\">Deaktiviert</option></optgroup>");
              client.println("</select><br></p>");
              client.println("<script> function setsbuschanneleinkanal() { var sel=document.getElementById('SbuschannelEinkanal'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?SbuschannelEinkanal='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('SbuschannelEinkanal'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(sbus_channel_einkanal) + "){s.options[i].selected=true;break;}} </script>");
              client.println("<p class=\"text2\" >Kompatibilitaets-Mode</p>");
              client.println("<p><select id=\"KompatibilitaetsMode\" class=\"buttonA\" onchange=\"setkompatibilitaetsmode()\">");
              client.println("<option value=\"0\">Normal</option><option value=\"1\">Ein</option>");
              client.println("</select><br></p>");
              client.println("<script> function setkompatibilitaetsmode() { var sel=document.getElementById('KompatibilitaetsMode'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?KompatibilitaetsMode='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('KompatibilitaetsMode'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(sbus_channel_einkanal_mode) + "){s.options[i].selected=true;break;}} </script>");
              client.println("<hr>");
              client.println("<p class=\"text2\" >Ebenen Umschaltung Kanal</p>");
              client.println("<p><select id=\"EbenenUmschaltungKanal\" class=\"buttonA\" onchange=\"setebenenumschaltungkanal()\">");
              client.println("<optgroup label=\"SBUS Kanal\"><option value=\"0\">SBUS Kanal 01</option><option value=\"1\">SBUS Kanal 02</option><option value=\"2\">SBUS Kanal 03</option><option value=\"3\">SBUS Kanal 04</option><option value=\"4\">SBUS Kanal 05</option><option value=\"5\">SBUS Kanal 06</option><option value=\"6\">SBUS Kanal 07</option><option value=\"7\">SBUS Kanal 08</option><option value=\"8\">SBUS Kanal 09</option><option value=\"9\">SBUS Kanal 10</option><option value=\"10\">SBUS Kanal 11</option><option value=\"11\">SBUS Kanal 12</option><option value=\"12\">SBUS Kanal 13</option><option value=\"13\">SBUS Kanal 14</option><option value=\"14\">SBUS Kanal 15</option><option value=\"15\">SBUS Kanal 16</option></optgroup>");
              client.println("<optgroup label=\"PWM Pin\"><option value=\"20\">PWM Pin 01</option><option value=\"21\">PWM Pin 02</option><option value=\"22\">PWM Pin 03</option><option value=\"23\">PWM Pin 04</option><option value=\"24\">PWM Pin 05</option><option value=\"25\">PWM Pin 06</option></optgroup>");
              client.println("<optgroup label=\"Optionen\"><option value=\"999\">Deaktiviert</option></optgroup>");
              client.println("</select><br></p>");
              client.println("<script> function setebenenumschaltungkanal() { var sel=document.getElementById('EbenenUmschaltungKanal'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?EbenenUmschaltungKanal='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('EbenenUmschaltungKanal'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(Source_Ebenen_Um_Kanal) + "){s.options[i].selected=true;break;}} </script>");
              client.println("<p class=\"text2\" >Ebenen Kanal</p>");
              client.println("<p><select id=\"EbenenKanal\" class=\"buttonA\" onchange=\"setebenenkanal()\">");
              client.println("<optgroup label=\"SBUS Kanal\"><option value=\"0\">SBUS Kanal 01</option><option value=\"1\">SBUS Kanal 02</option><option value=\"2\">SBUS Kanal 03</option><option value=\"3\">SBUS Kanal 04</option><option value=\"4\">SBUS Kanal 05</option><option value=\"5\">SBUS Kanal 06</option><option value=\"6\">SBUS Kanal 07</option><option value=\"7\">SBUS Kanal 08</option><option value=\"8\">SBUS Kanal 09</option><option value=\"9\">SBUS Kanal 10</option><option value=\"10\">SBUS Kanal 11</option><option value=\"11\">SBUS Kanal 12</option><option value=\"12\">SBUS Kanal 13</option><option value=\"13\">SBUS Kanal 14</option><option value=\"14\">SBUS Kanal 15</option><option value=\"15\">SBUS Kanal 16</option></optgroup>");
              client.println("<optgroup label=\"PWM Pin\"><option value=\"20\">PWM Pin 01</option><option value=\"21\">PWM Pin 02</option><option value=\"22\">PWM Pin 03</option><option value=\"23\">PWM Pin 04</option><option value=\"24\">PWM Pin 05</option><option value=\"25\">PWM Pin 06</option></optgroup>");
              client.println("<optgroup label=\"Optionen\"><option value=\"999\">Deaktiviert</option></optgroup>");
              client.println("</select><br></p>");
              client.println("<script> function setebenenkanal() { var sel=document.getElementById('EbenenKanal'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?EbenenKanal='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('EbenenKanal'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(Source_Ebenen_Kanal) + "){s.options[i].selected=true;break;}} </script>");
              client.println("<hr>");
              client.println("<p class=\"text2\" >Hardwareconfig</p>");
              client.println("<p><select id=\"HardwareConfig\" class=\"buttonA\" onchange=\"setHardwareConfig()\">");
              client.println("<option value=\"0\">V1</option><option value=\"1\">V2</option>");
              client.println("</select><br></p>");
              client.println("<script> function setHardwareConfig() { var sel=document.getElementById('HardwareConfig'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?HardwareConfig='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
              client.println("<script> var s=document.getElementById('HardwareConfig'); for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(Hardware_Config) + "){s.options[i].selected=true;break;}} </script>");
              client.println("<p><a href=\"/save\"><button class=\"button button2\">Save</button></a></p>");
              client.println("<br /><br />");
              client.println("<p><a href=\"/Sound1/on\"><button class=\"button button2\">Sound1</button></a></p>");
              client.println("<p><a href=\"/Sound2/on\"><button class=\"button button2\">Sound2</button></a></p>");
              client.println("<p><a href=\"/Sound3/on\"><button class=\"button button2\">Sound3</button></a></p>");
              client.println("<p><a href=\"/Sound4/on\"><button class=\"button button2\">Sound4</button></a></p>");
              break;

            case 10:
              client.println("<p class=\"text2\" ><b>Debug Info</b></p>");
              client.println("<p><a href=\"/back\"><button class=\"button button3\">Back</button></a>");
              client.println("<a href=\"/next\"><button class=\"button button4\">Next</button></a></p>");
              client.println("<br /><br />");
              client.println("<div class=\"left\" >");
              client.println("<p> iBus K1: " + String(ibus_ch[0]));
              client.println("<br> iBus K2: " + String(ibus_ch[1]));
              client.println("<br> iBus K3: " + String(ibus_ch[2]));
              client.println("<br> iBus K4: " + String(ibus_ch[3]));
              client.println("<br> iBus K5: " + String(ibus_ch[4]));
              client.println("<br> iBus K6: " + String(ibus_ch[5]));
              client.println("<br> iBus K7: " + String(ibus_ch[6]));
              client.println("<br> iBus K8: " + String(ibus_ch[7]) + "</p><hr>");
              client.println("<p> PWM PIN 1: " + String(PWM_pulse_width[0]));
              client.println("<br> PWM PIN 2: " + String(PWM_pulse_width[1]));
              client.println("<br> PWM PIN 3: " + String(PWM_pulse_width[2]));
              client.println("<br> PWM PIN 4: " + String(PWM_pulse_width[3]));
              client.println("<br> PWM PIN 5: " + String(PWM_pulse_width[4]));
              client.println("<br> PWM PIN 6: " + String(PWM_pulse_width[5]) + "</p><hr>");
              client.println("<p> Konfig Hardware: "      + String(Hardware_Config));
              client.println("<br> Konfig Motor Start: "  + String(Source_Start_Sound[0]));
              client.println("<br> Konfig Sound 1 Start: "+ String(Source_Start_Sound[1]));
              client.println("<br> Konfig Sound 2 Start: "+ String(Source_Start_Sound[2]));
              client.println("<br> Konfig Sound 3 Start: "+ String(Source_Start_Sound[3]));
              client.println("<br> Konfig Sound 4 Start: "+ String(Source_Start_Sound[4]));
              client.println("<br> Konfig Sound 5 Start: "+ String(Source_Start_Sound[5]));
              client.println("<br> Konfig Sound 6 Start: "+ String(Source_Start_Sound[6]));
              client.println("<br> Konfig Sound 7 Start: "+ String(Source_Start_Sound[7]));
              client.println("<br> Konfig Sound 8 Start: "+ String(Source_Start_Sound[8]));
              client.println("<br> Konfig Speed Sound 1: "+ String(Source_Speed_Sound_0));
              client.println("<br> Konfig Gas Rampe: "    + String(throttle_ramp));
              client.println("<br> Konfig Totband: "      + String(throttle_dead_band));
              client.println("<br> Konfig Eben Kanal Umschalter: " + String(Source_Ebenen_Um_Kanal));
              client.println("<br> Konfig Eben Kanal Wert: "       + String(Source_Ebenen_Kanal) + "</p></div>");
              break;
          }

          // Gemeinsame JS-Funktionen (SoundON-Select + Slider)
          client.println("<script> function setsoundon() { var sel=document.getElementById('SoundON'); var xhr=new XMLHttpRequest(); xhr.open('GET','/?SoundON='+sel.options[sel.selectedIndex].value+'&',true); xhr.send(); } </script>");
          client.println("<script> var s=document.getElementById('SoundON'); if(s){for(var i=0;i<s.options.length;i++){if(s.options[i].value==" + String(Source_Start_Sound[Menu]) + "){s.options[i].selected=true;break;}}} </script>");
          client.println("<script> function setVolumenSound(p){document.getElementById('textVolumenSound').innerHTML=p; var xhr=new XMLHttpRequest(); xhr.open('GET','/?VolumenSound='+p+'&',true); xhr.send();} </script>");
          client.println("<script> function setDrehzahlmin(p){document.getElementById('textDrehzahlmin').innerHTML=p+' %'; var xhr=new XMLHttpRequest(); xhr.open('GET','/?Drehzahlmin='+p+'&',true); xhr.send();} </script>");
          client.println("<script> function setDrehzahlmax(p){document.getElementById('textDrehzahlmax').innerHTML=p+' %'; var xhr=new XMLHttpRequest(); xhr.open('GET','/?Drehzahlmax='+p+'&',true); xhr.send();} </script>");
          client.println("<script> function setshutdowndelay(p){document.getElementById('textshutdowndelay').innerHTML=p+' s'; var xhr=new XMLHttpRequest(); xhr.open('GET','/?shutdowndelay='+p+'&',true); xhr.send();} </script>");
          client.println("<script> function setthrottle_ramp(p){document.getElementById('textthrottle_ramp').innerHTML=p+' %/s'; var xhr=new XMLHttpRequest(); xhr.open('GET','/?ThrottleRamp='+p+'&',true); xhr.send();} </script>");
          client.println("<script> function setthrottle_dead_band(p){document.getElementById('textthrottle_dead_band').innerHTML=p+' %'; var xhr=new XMLHttpRequest(); xhr.open('GET','/?ThrottleDeadBand='+p+'&',true); xhr.send();} </script>");

          client.println("</body></html>");
          client.println();
          break;
        } else {
          currentLine = "";
        }
      } else if (c != '\r') {
        currentLine += c;
      }
    }
  }

  // Puffer und Verbindung schliessen
  header_len = 0;
  header_buf[0] = '\0';
  client.stop();
  DEBUG_PRINTLN("Client disconnected.");
}
