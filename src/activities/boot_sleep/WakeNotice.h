#pragma once

class GfxRenderer;

// Shows "Waking up" over the sleep image and returns while the screen is still drawing it, so
// loading the first screen is not delayed.
void showWakeNotice(GfxRenderer& renderer);
