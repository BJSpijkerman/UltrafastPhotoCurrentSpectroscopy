

#ifndef MMIO_HPP
#define MMIO_HPP

#include <cstdint>

namespace esp32::hal::detail {

inline void mmio_write(uintptr_t addr, uint32_t val)
{
	*reinterpret_cast<volatile uint32_t*>(addr) = val;
}

inline uint32_t mmio_read(uintptr_t addr)
{
	return *reinterpret_cast<volatile uint32_t*>(addr);
}

inline void mmio_set_bits(uintptr_t addr, uint32_t mask)
{
	mmio_write(addr, mmio_read(addr) | mask);
}

inline void mmio_clear_bits(uintptr_t addr, uint32_t mask)
{
	mmio_write(addr, mmio_read(addr) & ~mask);
}

inline void mmio_modify(uintptr_t addr, uint32_t clear_mask, uint32_t set_mask)
{
	mmio_write(addr, (mmio_read(addr) & ~clear_mask) | set_mask);
}

} // namespace esp32::hal::detail

#endif
