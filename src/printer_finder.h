#pragma once

#include <optional>
#include <vector>

#include "printer_discovery.h"

// Asks the network for printers over mDNS. Blocks for about 6 seconds: two queries of 3 s.
// Nothing when mDNS is not running.
std::optional<std::vector<FoundPrinter>> findPrinters();
