// f3-nx 1.0.2: a disc's own default.xex (version 1) turned into title update 3's at load (f3_tu3_convert.cpp).
#pragma once

namespace f3::tu3_convert {
// Before the XEX is loaded (OnPreSetup): registers the conversion with the loader (UserModule::SetXexConverter).
void Install();
}  // namespace f3::tu3_convert
