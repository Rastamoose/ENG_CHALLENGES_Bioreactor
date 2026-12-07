"""Host checks for the gateway; run python3 networker/test_networker.py."""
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
#include <vector>
#include <utility>
using byte=uint8_t;
constexpr int D0=0,D1=1,SERIAL_8N1=0,WIFI_STA=1,WL_CONNECTED=3;
inline uint32_t clockMs=0;
inline uint32_t millis() { return clockMs; }
struct FakeSerial {
 std::string input,output;
 int space=128;
 void begin(int) {}
 void begin(int,int,int rx,int tx) { if(rx!=D0 || tx!=D1) __builtin_abort(); }
 int available() { return input.size(); }
 int read() { char c=input.front(); input.erase(0,1); return c; }
 int availableForWrite() { return space; }
 size_t write(const uint8_t *p,size_t n) { output.append((const char*)p,n); return n; }
 size_t write(uint8_t c) { output.push_back(c); return 1; }
 template<class T> void print(T) {}
 template<class T> void println(T) {}
 void println() {}
};
inline FakeSerial Serial,Serial2;
'''
WIFI = r'''
#pragma once
#include <Arduino.h>
class WiFiClient { public: void setTimeout(int) {} };
struct FakeWiFi {
 int state=WL_CONNECTED;
 void mode(int) {}
 void setAutoReconnect(bool) {}
 void begin(const char*,const char*) {}
 int status() { return state; }
 std::string macAddress() { return "00:11:22:33:44:55"; }
};
inline FakeWiFi WiFi;
'''
MQTT = r'''
#pragma once
#include <WiFi.h>
class PubSubClient {
 public:
 bool online=true,connectOk=true,subscribeOk=true;
 int attempts=0,loops=0,onlineFailures=0,onlineAttempts=0;
 std::vector<std::pair<std::string,std::string>> messages;
 std::vector<std::string> subscriptions;
 PubSubClient(WiFiClient&);
 void (*callback)(char*,byte*,unsigned int)=nullptr;
 void setServer(const char*,int) {}
 void setCallback(void (*fn)(char*,byte*,unsigned int)) { callback=fn; }
 void setKeepAlive(int) {}
 void setSocketTimeout(int) {}
 bool connected() { return online; }
 bool connect(const char*,const char*,const char*,const char*,int,bool,const char*) { ++attempts; return online=connectOk; }
 bool subscribe(const char *topic) { subscriptions.emplace_back(topic); return subscribeOk; }
 bool publish(const char *topic,const char *value,bool=false) {
  if(!online) return false;
  if(std::string(topic)=="bioreactor/status" && std::string(value)=="online") {
    ++onlineAttempts;
    if(onlineFailures>0) { --onlineFailures; return false; }
  }
  messages.emplace_back(topic,value); return true;
 }
 bool loop() { ++loops; return online; }
 void disconnect() { online=false; }
};
inline PubSubClient *testMqtt=nullptr;
inline PubSubClient::PubSubClient(WiFiClient&) { testMqtt=this; }
'''
TEST = r'''
#include <cassert>
#include <PubSubClient.h>
#include "networker.ino"
void send(const char *topic, const std::string &payload) {
 testMqtt->callback((char*)topic,(byte*)payload.data(),payload.size());
}
void uart(const std::string &line) {
 Serial2.input=line;
 while(Serial2.available()) Gateway::update();
}
std::string latest(const char *topic) {
 for(auto i=testMqtt->messages.rbegin(); i!=testMqtt->messages.rend(); ++i) if(i->first==topic) return i->second;
 return "";
}
int main() {
 setup();
 auto &mqtt=*testMqtt;
 send("bioreactor/commands/setpoint/temp","30"); assert(Serial2.output=="temp 30\n");
 Serial2.output.clear();
 send("bioreactor/commands/setpoint/ph","7.2"); assert(Serial2.output=="ph 7.2\n");
 send("bioreactor/commands/setpoint/rpm","500"); assert(Serial2.output=="ph 7.2\nrpm 500\n");
 Serial2.output.clear();
 send("bioreactor/commands/setpoint/temp","temp 30");
 send("bioreactor/commands/control/stop","stop"); assert(Serial2.output=="temp 30\nstop\n");
 Serial2.output.clear();
 for(const char *bad : {"nan","inf","36","30\nstop","30 extra",""}) send("bioreactor/commands/setpoint/temp",bad);
 send("bioreactor/commands/setpoint/rpm","500.5");
 send("bioreactor/commands/setpoint/ph","3");
 send("bioreactor/commands/setpoint/temp",std::string("30\0stop",7));
 send("bioreactor/commands/setpoint/temp",std::string(1000,'x'));
 send("bioreactor/mock/broker-to-esp32/commands/setpoint/temp","30");
 send("bioreactor/commands-other","stop");
 assert(Serial2.output.empty());
 Serial2.space=0; send("bioreactor/commands/setpoint/temp","30"); assert(Serial2.output.empty());
 assert(latest("bioreactor/controller/result")=="gateway: UART busy"); Serial2.space=128;
 clockMs=1234;
 uart("30.10,7.02,500,0,310,0,1\r\n");
 assert(latest("bioreactor/sensors/data")==R"({"temp":30.10,"ph":7.02,"rpm":500,"elapsed_ms":1234})");
 assert(latest("bioreactor/actuators/state")==R"({"heater_on":0,"motor_pwm":310,"base_on":0,"acid_on":1,"elapsed_ms":1234})");
 uart("nan,nan,0,0,0,0,0\n");
 assert(latest("bioreactor/sensors/data")==R"({"temp":null,"ph":null,"rpm":0,"elapsed_ms":1234})");
 auto before=mqtt.messages.size();
 for(const char *bad : {"30,7,500\n","30,7,500,0,310,0,0,extra\n","30,7,500,2,310,0,0\n","30,7,500,0,1024,0,0\n","30,7,500,0,310,1,1\n","30,7,-1,0,310,0,0\n","inf,7,500,0,310,0,0\n","30,7,500.5,0,310,0,0\n","30,7,500,0,310,0,0 junk\n"}) uart(bad);
 assert(mqtt.messages.size()==before);
 uart(std::string(200,'x')+"\n30,7,500,0,310,0,0\n"); assert(mqtt.messages.size()==before+2);
 before=mqtt.messages.size(); uart(std::string("30,7,500")+std::string(1,'\0')+",0,310,0,0\n"); assert(mqtt.messages.size()==before);
 auto resultBefore=latest("bioreactor/controller/result");
 uart("# o"); assert(latest("bioreactor/controller/result")==resultBefore);
 uart("k\n"); assert(latest("bioreactor/controller/result")=="controller: ok");
 uart("# rejected\n"); assert(latest("bioreactor/controller/result")=="controller: rejected");
 clockMs=UINT32_MAX-50; Gateway::begin(); clockMs=49;
 before=mqtt.messages.size(); uart("30,7,"); assert(mqtt.messages.size()==before);
 uart("500,0,310,0,0\n"); assert(latest("bioreactor/sensors/data")==R"({"temp":30.00,"ph":7.00,"rpm":500,"elapsed_ms":100})");
 clockMs=0; Gateway::begin();
 // UART keeps draining without a network; do not replay old telemetry after reconnect.
 mqtt.online=false; WiFi.state=0; uart("30,7,500,0,310,0,0\n"); assert(Serial2.input.empty());
 mqtt.connectOk=false; WiFi.state=WL_CONNECTED; clockMs=5000; loop();
 int attempts=mqtt.attempts; loop(); assert(mqtt.attempts==attempts);
 clockMs=10000; loop(); assert(mqtt.attempts==attempts+1);
 mqtt.onlineFailures=2; mqtt.connectOk=true; clockMs=15000; loop(); assert(mqtt.online);
 assert(mqtt.onlineAttempts==1 && latest("bioreactor/status").empty());
 uart("30,7,500,0,310,0,0\n"); assert(Serial2.input.empty());
 loop(); assert(mqtt.onlineAttempts==1);
 clockMs=16000; loop(); assert(mqtt.onlineAttempts==2);
 clockMs=17000; loop(); assert(mqtt.onlineAttempts==3);
 assert(latest("bioreactor/status")=="online");
 assert(mqtt.subscriptions.size()>=2);
 mqtt.online=false; mqtt.subscribeOk=false; clockMs=20000; loop(); assert(!mqtt.online);
}
'''
with tempfile.TemporaryDirectory(prefix="bioreactor-network-") as directory:
    work=Path(directory)
    for name, contents in (("Arduino.h",ARDUINO),("WiFi.h",WIFI),("PubSubClient.h",MQTT),("test.cpp",TEST)):
        (work/name).write_text(contents)
    subprocess.run(["g++","-std=c++17","-Wall","-Wextra","-Werror","-I",str(work),"-I",str(SOURCE),"-include","Arduino.h",str(work/"test.cpp"),*[str(SOURCE/f"{name}.cpp") for name in ("protocol","gateway")],"-o",str(work/"test")],check=True)
    subprocess.run([str(work/"test")],check=True)
    print("Networker checks passed")
