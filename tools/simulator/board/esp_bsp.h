#pragma once
// Touch and sound chips share a bus on the board; there is none here.
inline int   bsp_i2c_init() { return 0; }
inline void *bsp_i2c_get_bus() { return nullptr; }
