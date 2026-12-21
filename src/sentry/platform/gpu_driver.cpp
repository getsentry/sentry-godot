#include "platform.h"

#include "sentry/util/text.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

using namespace godot;

namespace sentry::platform {

#if defined(LINUX_ENABLED) && defined(__linux__)

namespace {

String _read_sysfs_line(const String &p_path) {
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::READ);
	return file.is_valid() ? file->get_line().strip_edges() : String();
}

GpuDriverInfo _read_gpu_driver(const String &p_vendor) {
	String vendor_id;
	if (p_vendor == "Intel" || p_vendor == "Intel Open Source Technology Center") {
		vendor_id = "0x8086";
	} else if (p_vendor == "AMD" || p_vendor == "ATI Technologies Inc." || p_vendor == "Advanced Micro Devices, Inc.") {
		vendor_id = "0x1002";
	} else if (p_vendor == "NVIDIA" || p_vendor == "nouveau") {
		vendor_id = "0x10de";
	} else {
		return {};
	}

	const String drm_path = "/sys/class/drm";
	Ref<DirAccess> drm = DirAccess::open(drm_path);
	if (drm.is_null()) {
		return {};
	}

	// Collect device paths matching the vendor ID.
	// E.g: /sys/class/drm/card1/device
	PackedStringArray device_paths;
	for (const String &entry : drm->get_directories()) {
		// Only card[0-9]+, excluding connectors like card0-HDMI-A-1.
		const int64_t length = entry.length();
		if (length <= 4 || !entry.begins_with("card")) {
			continue;
		}
		bool is_card = true;
		for (int64_t i = 4; i < length; ++i) {
			if (!util::is_numeric_ascii(entry[i])) {
				is_card = false;
				break;
			}
		}
		if (!is_card) {
			continue;
		}

		const String device = drm_path.path_join(entry).path_join("device");
		if (_read_sysfs_line(device.path_join("vendor")) == vendor_id) {
			device_paths.push_back(device);
		}
	}

	GpuDriverInfo result;
	for (const String &device : device_paths) {
		const String driver = drm->read_link(device.path_join("driver")).get_file();
		if (driver.is_empty() || (!result.name.is_empty() && result.name != driver)) {
			return {};
		}
		const String version = _read_sysfs_line(device.path_join("driver/module/version"));
		// The vendor alone can't distinguish multiple cards. Only report shared fields.
		if (result.name.is_empty()) {
			result.name = driver;
			result.version = version;
		} else if (result.version != version) {
			result.version = String();
		}
	}
	return result;
}

} // unnamed namespace

#endif

GpuDriverInfo get_video_adapter_driver_info(const String &p_vendor, RenderingDevice::DeviceType p_type) {
#if defined(LINUX_ENABLED) && defined(__linux__)
	if (p_type == RenderingDevice::DEVICE_TYPE_CPU || p_type == RenderingDevice::DEVICE_TYPE_VIRTUAL_GPU) {
		// Avoid falling back to OS::get_video_adapter_driver_info(). It runs lspci,
		// which can wake a suspended GPU and block startup for about two seconds.
		// See https://github.com/getsentry/sentry-godot/issues/1187
		return {};
	}

	return _read_gpu_driver(p_vendor);
#else
	const PackedStringArray info = OS::get_singleton()->get_video_adapter_driver_info();
	if (info.size() < 2) {
		return {};
	}
	return { info[0], info[1] };
#endif
}

} // namespace sentry::platform
