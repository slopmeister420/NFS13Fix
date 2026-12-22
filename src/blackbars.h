#pragma once

// photo mode and the crash camera keep the full picture on screens wider than 16:9. menus keep
// their black bars. safe to call from DllMain.
namespace blackbars {

void Init();

} // namespace blackbars
