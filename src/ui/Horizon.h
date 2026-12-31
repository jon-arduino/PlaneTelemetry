// Virtual horizon.  Redraws its whole rectangle, and only when the attitude has moved visibly.
// It shows what the plane is doing a moment ago: it is not for flying by.
#pragma once
#include "Ui.h"

namespace ui {

class Horizon {
public:
    explicit Horizon(const Rect &r) : _r(r) {}
    void forget() { _shown = Shown::Nothing; }
    void update(ESP32PhoneDisplay &d, bool fresh, float roll, float pitch);
private:
    void drawAttitude(ESP32PhoneDisplay &d, float roll, float pitch);
    void drawNoData(ESP32PhoneDisplay &d);
    enum class Shown { Nothing, NoData, Attitude } _shown = Shown::Nothing;
    Rect  _r;
    float _roll = 0, _pitch = 0;
};

}
