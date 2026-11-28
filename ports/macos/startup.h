#pragma once

namespace macstartup {
enum class State { Off, On, RequiresApproval, Unavailable };

State state();
bool set(bool enabled);
}
