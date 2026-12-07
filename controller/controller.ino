// Arduino does not compile arbitrary subfolders; include the flat modules explicitly.
#include "subsystems/stirring.cpp"
#include "subsystems/temperature.cpp"
#include "subsystems/ph.cpp"
#include "interface.h"

void setup() {
  Stirring::begin();
  Temperature::begin();
  PH::begin();
  Interface::begin();
}

void loop() {
  Interface::readCommands();
  Stirring::update();
  Temperature::update();
  PH::update();
  Interface::report();
}
