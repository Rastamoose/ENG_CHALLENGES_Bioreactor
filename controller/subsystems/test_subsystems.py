"""Host checks with fake Arduino IO; run with python3 controller/subsystems/test_subsystems.py."""
from pathlib import Path
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parent
ARDUINO = r'''
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string>
using byte = uint8_t;
constexpr int D0=0, D1=1, D2=2, D4=4, D7=7, D8=8, D10=10, A0=17, A3=20, LED_BUILTIN=13;
constexpr int OUTPUT=1, INPUT=0, INPUT_PULLUP=2, LOW=0, HIGH=1, RISING=1, SERIAL_8N1=0;
#define ARDUINO_ISR_ATTR
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) ((void)(x))
#define portEXIT_CRITICAL(x) ((void)(x))
#define portENTER_CRITICAL_ISR(x) ((void)(x))
#define portEXIT_CRITICAL_ISR(x) ((void)(x))
inline uint32_t clockMs=0, clockUs=0;
inline int adc=2048, phAdc=1543, reads=0, duties[32]={}, channels[32]={}, levels[32]={};
inline double frequencies[4]={};
inline bool pwmOk=true;
inline void (*hallISR)()=nullptr;
inline uint32_t millis() { return clockMs; }
inline uint32_t micros() { return clockUs; }
inline void pinMode(int,int) {}
inline void digitalWrite(int pin,int value) { levels[pin]=value; }
inline int analogRead(int pin) { ++reads; return pin==A0 ? phAdc : adc; }
inline void analogReadResolution(int bits) { if(bits!=12) __builtin_abort(); }
inline int digitalPinToInterrupt(int p) { return p; }
inline void attachInterrupt(int,void (*f)(),int) { hallISR=f; }
#if ESP_ARDUINO_VERSION_MAJOR >= 3
inline bool ledcAttachChannel(int pin,int hz,int,int channel) {
  channels[pin]=channel; frequencies[channel/2]=hz; return pwmOk;
}
inline bool ledcAttach(int pin,int hz,int bits) { return ledcAttachChannel(pin,hz,bits,0); }
inline bool ledcWrite(int pin,int duty) { duties[channels[pin]]=duty; return true; }
#else
inline double ledcSetup(int ch,int hz,int) { frequencies[ch/2]=hz; return pwmOk ? hz : 0; }
inline void ledcAttachPin(int pin,int ch) { channels[pin]=ch; }
inline void ledcWrite(int ch,int duty) { duties[ch]=duty; }
#endif
struct FakeUART {
  std::string input, output;
  int space=128;
  void begin(int,int,int rx,int tx) { if(rx!=D0 || tx!=D1) __builtin_abort(); }
  int available() { return input.size(); }
  int read() { char c=input.front(); input.erase(0,1); return c; }
  int availableForWrite() { return space; }
  size_t write(const uint8_t *data,size_t size) { output.append((const char*)data,size); return size; }
};
inline FakeUART Serial1;
'''
TEST = r'''
#include <cassert>
#include <cmath>
#include "stirring.h"
#include "temperature.h"
#include "ph.h"
#include "../interface.cpp"
#include <Arduino.h>
void tick(uint32_t ms) { clockMs=ms; clockUs=ms*1000U; }
int main() {
  // Calling update before begin must not touch IO.
  Temperature::update(); Stirring::update();
  assert(reads==0 && duties[0]==0 && duties[2]==0);
  assert(!Stirring::setTarget(500));
  Temperature::begin(); Stirring::begin();
  assert(frequencies[0]==7800 && frequencies[1]==20000);
  assert(channels[D4]==2 && channels[D10]==0);
  assert(duties[0]==0 && duties[2]==0);
  assert(Temperature::setTarget(35));
  assert(!Temperature::setTarget(NAN));
  assert(!Temperature::setTarget(36));
  tick(99); Temperature::update(); assert(reads==0);
  tick(100); Temperature::update(); assert(reads==1 && duties[2]==639);
  assert(std::isfinite(Temperature::getTemperature()));
  adc=4095; tick(200); Temperature::update();
  assert(duties[2]==0 && std::isnan(Temperature::getTemperature()));
  adc=0; tick(300); Temperature::update(); assert(duties[2]==0);
  adc=2048; tick(400); Temperature::update(); assert(duties[2]==639);
  // In-band temperatures preserve the prior heater state.
  auto sample = [](float celsius, uint32_t ms) {
    const float r=10000*std::exp(4225*(1/(celsius+273.15f)-1/298.15f));
    adc=std::lround(4095*r/(10000+r)); tick(ms); Temperature::update();
  };
  sample(35,500); assert(duties[2]==639);
  sample(36,600); assert(duties[2]==0);
  sample(35,700); assert(duties[2]==0);
  sample(34,800); assert(duties[2]==639);
  Temperature::stop(); assert(duties[2]==0);
  tick(900); Temperature::update(); assert(duties[2]==0);
  // Temperature timing continues across millis rollover, without catch-up bursts.
  tick(UINT32_MAX-50); Temperature::begin();
  assert(Temperature::setTarget(35));
  int before=reads;
  tick(48); Temperature::update(); assert(reads==before);
  tick(49); Temperature::update(); assert(reads==before+1);
  Temperature::update(); assert(reads==before+1);
  tick(1000); Temperature::update(); assert(reads==before+2);
  Temperature::update(); assert(reads==before+2);
  Temperature::stop();
  tick(0); Stirring::begin();
  assert(Stirring::setTarget(500));
  tick(10); Stirring::update(); assert(duties[0]==2);
  assert(!Stirring::setTarget(249) && duties[0]==0);
  assert(!Stirring::setTarget(1001) && duties[0]==0);
  assert(Stirring::setTarget(500));
  tick(20); Stirring::update(); assert(duties[0]==2);
  assert(Stirring::setTarget(0) && duties[0]==0);
  assert(Stirring::setTarget(500));
  tick(3020); Stirring::update(); assert(duties[0]==0);
  assert(Stirring::getStatus()!=nullptr);
  assert(Stirring::setTarget(500));
  tick(3030); Stirring::update(); assert(duties[0]>0);
  Stirring::stop(); assert(duties[0]==0);
  // A valid 500 RPM Hall signal should be measured, then loss must stop the motor.
  assert(Stirring::setTarget(500));
  for(int i=0; i<100; ++i) { clockUs+=1714; clockMs=clockUs/1000; hallISR(); Stirring::update(); }
  assert(Stirring::getRpm()>400 && duties[0]>0);
  clockUs+=100001; clockMs=clockUs/1000; Stirring::update(); assert(duties[0]==0);
  Stirring::begin();
  clockUs+=10000; clockMs=clockUs/1000; Stirring::update(); assert(Stirring::getRpm()==0);
  // Persistent implausibly fast Hall edges trip the motor.
  assert(Stirring::setTarget(500));
  for(int i=0; i<5; ++i) { clockUs+=100; hallISR(); }
  clockUs+=10000; clockMs=clockUs/1000; Stirring::update(); assert(duties[0]==0);
  // pH sampling never blocks; doses end on time and respect the mixing wait.
  tick(0); PH::begin(); assert(PH::setTarget(7)); phAdc=1450;
  for(int i=1; i<=39; ++i) { tick(i*20); PH::update(); assert(!levels[D7] && !levels[D8]); }
  tick(800); PH::update(); assert(levels[D7] && !levels[D8]);
  assert(!PH::setTarget(NAN));
  tick(1799); PH::update(); assert(levels[D7]);
  tick(1800); PH::update(); assert(!levels[D7]);
  tick(181799); PH::update(); assert(!levels[D7]);
  tick(181800); PH::update(); assert(levels[D7]);
  PH::stop(); assert(!levels[D7] && !levels[D8]);
  tick(0); PH::begin(); assert(PH::setTarget(7)); phAdc=1650;
  for(int i=1; i<=40; ++i) { tick(i*20); PH::update(); }
  assert(!levels[D7] && levels[D8]);
  phAdc=4095; tick(820); PH::update();
  assert(!levels[D7] && !levels[D8] && std::isnan(PH::getPH()));
  assert(!PH::setTarget(7)); // Faults latch until begin()/reboot.
  tick(UINT32_MAX-500); PH::begin(); assert(PH::setTarget(7)); phAdc=1450;
  const uint32_t start=clockMs;
  for(int i=1; i<=90; ++i) { tick(start+i*20U); PH::update(); }
  assert(!levels[D7] && !levels[D8]); // Dose ends across millis rollover.
  PH::stop();
  // Safety uses elapsed time, not the number of loop iterations.
  tick(0); PH::begin(); assert(PH::setTarget(7)); phAdc=1250;
  for(int i=1; i<=40; ++i) { tick(i*20); PH::update(); }
  for(int i=0; i<1000; ++i) PH::update();
  assert(PH::getStatus()==nullptr);
  tick(5799); PH::update(); assert(PH::getStatus()==nullptr);
  tick(5800); PH::update(); assert(PH::getStatus()!=nullptr && !levels[D7]);
  // A repeated setpoint must not reset dose budgets or bypass mixing time.
  tick(0); PH::begin(); assert(PH::setTarget(7)); phAdc=1450;
  for(uint32_t ms=20; ms<=3800000; ms+=20) {
    tick(ms); PH::update();
    if(ms%1000==0) PH::setTarget(7);
  }
  assert(PH::getStatus()!=nullptr && !PH::setTarget(7));
  tick(0); PH::begin(); Temperature::begin(); Stirring::begin(); Interface::begin();
  auto command = [](const char *text) { Serial1.input=text; while(Serial1.available()) Interface::readCommands(); };
  command("rpm 500\nph 7\ntemp 30\n");
  tick(100); Stirring::update(); assert(duties[0]>0);
  assert(!PH::getStatus());
  command("rpm nan\nrpm 500 extra\nrpm 1001\nrpm 500.5\n");
  assert(duties[0]>0); // Rejected commands leave the previous setpoints alone.
  command("stop\r\n"); assert(!duties[0] && !duties[2] && !levels[D7] && !levels[D8]);
  command("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\nph 7\n");
  assert(!PH::getStatus());
  Serial1.output.clear(); Serial1.space=0; tick(1000); Interface::report(); assert(Serial1.output.empty());
  Serial1.space=128; tick(2000); Interface::report(); assert(!Serial1.output.empty());
  pwmOk=false; Temperature::begin(); Stirring::begin();
  tick(clockMs+100); Temperature::update();
  assert(duties[2]==0 && !Stirring::setTarget(500) && duties[0]==0);
}
'''

with tempfile.TemporaryDirectory(prefix="bioreactor-test-") as directory:
    work = Path(directory)
    (work / "Arduino.h").write_text(ARDUINO)
    (work / "test.cpp").write_text(TEST)
    for version in (2, 3):
        (work / "esp_arduino_version.h").write_text(f"#define ESP_ARDUINO_VERSION_MAJOR {version}\n")
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", f"-DESP_ARDUINO_VERSION_MAJOR={version}", "-I", str(work), "-I", str(SOURCE), str(work/"test.cpp"), str(SOURCE/"stirring.cpp"), str(SOURCE/"temperature.cpp"), str(SOURCE/"ph.cpp"), "-o", str(work/"test")], check=True)
        subprocess.run([str(work/"test")], check=True)
        print(f"Subsystem checks passed (core {version}.x API)")
