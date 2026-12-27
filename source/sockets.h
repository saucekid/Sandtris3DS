#pragma once
// The console's sockets and curl can only be started once, and both an online match and the updater need them. The last to leave stops them.
namespace sockets {
bool take();
void give();
bool wifi();                                      // the console says it is connected; true too when it does not say
}
