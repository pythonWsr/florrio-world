#pragma once

namespace florr::client::core {

// Standard math owns its coefficient data; this hook remains for callers that
// initialize all client numeric services together.
void initialize_logarithm_data() noexcept;

}  // namespace florr::client::core
