#include "station.h"

namespace hud {

bool station_active(const Prefs &, bool) { return false; }

bool minute_redraw(bool, Page) { return true; }

std::string station_label(const std::optional<WallTime> &) { return ""; }

int64_t room_every_ms(bool) { return 60'000; }

std::vector<std::string> waiting_lines(bool) { return {}; }

RadioCall StationRadio::step(int64_t, bool, bool) { return RadioCall::Off; }

}  // namespace hud
