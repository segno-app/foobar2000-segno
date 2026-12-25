#pragma once

#include "segno/bridge_service.h"

// The one service of the process, on top of foobar2000. Made by the first call: Columns UI makes its panels before foobar2000 tells the
// components that it is ready. Main thread only.
segno::bridge_service& the_service();

// The same, when it is there already; any thread. It is never deleted: decoders and late calls may still hold it.
segno::bridge_service* the_service_if_made();
