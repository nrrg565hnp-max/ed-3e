/**
 * @file mercenary.cpp
 *
 * ed-3e mercenary data. The full system (recruitment, AI, panels) is built on
 * top of this in later stages; for now this holds the persistent state.
 */
#include "ed3e/mercenary.hpp"

namespace devilution {

MercenaryState MercenaryStateData;

void ResetMercenaryState()
{
	MercenaryStateData = MercenaryState {};
}

} // namespace devilution
