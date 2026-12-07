// f3-nx 1.0.0: the start-up check that the player's default.xex is the recompiled build (f3_image_check.cpp).
#pragma once

namespace rex {
class Runtime;
}

namespace f3::image_check {
// Right after the XEX is loaded, before the game starts. Exits with a message on screen when the build differs.
void Verify(rex::Runtime *runtime);
}  // namespace f3::image_check
