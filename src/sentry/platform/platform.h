#pragma once

#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace sentry::platform {

// Queries process RSS (working set on Windows) in bytes.
// Leaves r_bytes unchanged on failure or unsupported platforms.
bool get_process_resident_memory(uint64_t &r_bytes);

// Queries the process physical footprint in bytes. Only available on Apple platforms.
// Unlike RSS, it includes compressed memory and excludes clean file-backed pages.
// Leaves r_bytes unchanged on failure or unsupported platforms.
bool get_process_memory_footprint(uint64_t &r_bytes);

struct GpuDriverInfo {
	godot::String name;
	godot::String version;
};

// Unavailable fields are left empty.
GpuDriverInfo get_video_adapter_driver_info(const godot::String &p_vendor, godot::RenderingDevice::DeviceType p_type);

} // namespace sentry::platform
