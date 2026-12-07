#include "gateway.h"

void setup() {
  Gateway::begin();
}

void loop() {
  Gateway::update();
}
