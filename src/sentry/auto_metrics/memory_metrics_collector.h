#pragma once

#include "metrics_collector.h"
#include "sentry/platform/platform.h"

namespace sentry {

class AutoMetricsAttributes;

// Collects process memory usage and Godot object and scene-tree node counts.
class MemoryMetricsCollector final : public MetricsCollector {
public:
	using MemoryReader = bool (*)(uint64_t &);

private:
	AutoMetricsAttributes &_attributes;
	uint64_t _deadline = 0;

	// Reads the resident memory used by the current process, in bytes.
	MemoryReader _read_used_memory;

	// Reads the physical footprint of the current process, in bytes.
	MemoryReader _read_memory_footprint;

protected:
	void _process(uint64_t p_now_usec) override;

public:
	explicit MemoryMetricsCollector(AutoMetricsAttributes &p_attributes,
			MemoryReader p_mem_reader = &sentry::platform::get_process_resident_memory,
			MemoryReader p_footprint_reader = &sentry::platform::get_process_memory_footprint) :
			_attributes(p_attributes), _read_used_memory(p_mem_reader), _read_memory_footprint(p_footprint_reader) {}

	void reset() override;
};

} // namespace sentry
