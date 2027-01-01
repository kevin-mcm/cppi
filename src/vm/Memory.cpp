/// @file Memory.cpp
/// @brief Implementation of Memory.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "vm/Memory.hpp"

#include <algorithm>
#include <cstddef>

namespace cppi::detail {

Memory::Memory(std::uint32_t global_cells) : top_(kStackBase + global_cells) {
    stack_.assign(top_, 0);
    stack_init_.assign(top_, 1);  // globals are zero-initialized
    stack_init_[0] = 0;
}

std::optional<std::uint32_t> Memory::push_frame(std::uint32_t cells) {
    if (thread_stack_ != nullptr) {
        return push_thread_frame(cells);
    }
    const std::uint64_t new_top = std::uint64_t{top_} + cells;
    if (new_top > kHeapBase) {
        return std::nullopt;
    }
    const std::uint32_t base = top_;
    top_ = static_cast<std::uint32_t>(new_top);
    if (stack_.size() < top_) {
        stack_.resize(std::max<std::size_t>(top_, stack_.size() * 2), 0);
        stack_init_.resize(stack_.size(), 0);
    }
    std::fill(stack_init_.begin() + static_cast<std::ptrdiff_t>(base),
              stack_init_.begin() + static_cast<std::ptrdiff_t>(top_), std::uint8_t{0});
    return base;
}

std::optional<std::uint32_t> Memory::push_thread_frame(std::uint32_t cells) {
    std::vector<std::size_t>& segments = thread_stack_->segments;
    const auto fits = [&](std::size_t segment) { return blocks_[segment].capacity - blocks_[segment].cells >= cells; };
    if (segments.empty() || !fits(segments.back())) {
        const auto free = std::ranges::find_if(free_segments_, fits);
        if (free != free_segments_.end()) {
            segments.push_back(*free);
            *free = free_segments_.back();
            free_segments_.pop_back();
        } else {
            const std::uint32_t size = std::max(cells, kSegmentCells << std::min<std::size_t>(segments.size(), 6));
            Block segment;
            segment.capacity = size;
            const auto added = add_block(size, segment);
            if (!added) {
                return std::nullopt;
            }
            segments.push_back(*added);
        }
    }
    Block& segment = blocks_[segments.back()];
    const std::uint32_t base = segment.start + segment.cells;
    segment.cells += cells;
    for (std::uint32_t i = 0; i < cells; ++i) {
        heap_init_[base - kHeapBase + i] = 0;
    }
    return base;
}

void Memory::pop_thread_frame(std::uint32_t base) noexcept {
    std::vector<std::size_t>& segments = thread_stack_->segments;
    while (!segments.empty()) {
        Block& segment = blocks_[segments.back()];
        if (base >= segment.start && base <= segment.start + segment.capacity) {
            segment.cells = base - segment.start;
            return;
        }
        segment.cells = 0;
        free_segments_.push_back(segments.back());
        segments.pop_back();
    }
}

void Memory::free_stack(ThreadStack& stack) {
    for (const std::size_t segment : stack.segments) {
        blocks_[segment].cells = 0;
        free_segments_.push_back(segment);
    }
    stack.segments.clear();
}

std::int64_t& Memory::cell(std::uint32_t address) noexcept {
    return address >= kHeapBase ? heap_[address - kHeapBase] : stack_[address];
}

std::int64_t Memory::value(std::uint32_t address) const noexcept {
    return address >= kHeapBase ? heap_[address - kHeapBase] : stack_[address];
}

bool Memory::initialized(std::uint32_t address) const noexcept {
    return (address >= kHeapBase ? heap_init_[address - kHeapBase] : stack_init_[address]) != 0;
}

void Memory::set_initialized(std::uint32_t address, bool value) noexcept {
    (address >= kHeapBase ? heap_init_[address - kHeapBase] : stack_init_[address]) = value ? 1 : 0;
}

const Memory::Block* Memory::block_at(std::uint32_t address) const {
    auto it = block_index_.upper_bound(address);
    if (it == block_index_.begin()) {
        return nullptr;
    }
    --it;
    const Block& b = blocks_[it->second];
    return address < b.start + std::max<std::uint32_t>(1, b.cells) ? &b : nullptr;
}

Memory::Fault Memory::check(std::int64_t pointer, std::uint32_t cells) const {
    if (pointer == 0) {
        return Fault::Null;
    }
    const std::uint32_t address = PackedPointer::address(pointer);
    const std::uint32_t begin = PackedPointer::begin(pointer);
    const std::uint32_t end = PackedPointer::end(pointer);
    if (address < begin || std::uint64_t{address} + cells > end || cells == 0) {
        return Fault::OutOfBounds;
    }
    if (address >= kHeapBase) {
        const Block* b = block_at(address);
        if (b == nullptr) {
            return Fault::Dangling;
        }
        if (!b->alive) {
            return Fault::UseAfterFree;
        }
        return std::uint64_t{address} + cells <= std::uint64_t{b->start} + b->cells ? Fault::None : Fault::OutOfBounds;
    }
    if (address < kStackBase || std::uint64_t{address} + cells > top_) {
        return Fault::Dangling;
    }
    return Fault::None;
}

Memory::Fault Memory::load(std::int64_t pointer, std::int64_t& value) const {
    if (const Fault f = check(pointer, 1); f != Fault::None) {
        return f;
    }
    const std::uint32_t address = PackedPointer::address(pointer);
    if (!initialized(address)) {
        return Fault::Uninitialized;
    }
    value = address >= kHeapBase ? heap_[address - kHeapBase] : stack_[address];
    return Fault::None;
}

Memory::Fault Memory::store(std::int64_t pointer, std::int64_t value) {
    if (const Fault f = check(pointer, 1); f != Fault::None) {
        return f;
    }
    const std::uint32_t address = PackedPointer::address(pointer);
    cell(address) = value;
    set_initialized(address, true);
    return Fault::None;
}

Memory::Fault Memory::fill(std::int64_t pointer, std::uint32_t cells, bool zero) {
    if (cells == 0) {
        return Fault::None;
    }
    if (const Fault f = check(pointer, cells); f != Fault::None) {
        return f;
    }
    const std::uint32_t address = PackedPointer::address(pointer);
    for (std::uint32_t i = 0; i < cells; ++i) {
        if (zero) {
            cell(address + i) = 0;
        }
        set_initialized(address + i, zero);
    }
    return Fault::None;
}

Memory::Fault Memory::copy(std::int64_t destination, std::int64_t source, std::uint32_t cells) {
    if (cells == 0) {
        return Fault::None;
    }
    if (const Fault f = check(source, cells); f != Fault::None) {
        return f;
    }
    if (const Fault f = check(destination, cells); f != Fault::None) {
        return f;
    }
    const std::uint32_t dst = PackedPointer::address(destination);
    const std::uint32_t src = PackedPointer::address(source);
    if (dst == src) {
        return Fault::None;
    }
    // Overlap-safe: copy through a buffer.
    std::vector<std::pair<std::int64_t, bool>> buffer(cells);
    for (std::uint32_t i = 0; i < cells; ++i) {
        buffer[i] = {cell(src + i), initialized(src + i)};
    }
    for (std::uint32_t i = 0; i < cells; ++i) {
        cell(dst + i) = buffer[i].first;
        set_initialized(dst + i, buffer[i].second);
    }
    return Fault::None;
}

std::optional<std::size_t> Memory::add_block(std::uint32_t size, const Block& block) {
    const std::uint64_t start = kHeapBase + heap_.size();
    if (start + size > kHeapLimit) {
        return std::nullopt;
    }
    heap_.resize(heap_.size() + size, 0);
    heap_init_.resize(heap_.size(), 0);
    blocks_.push_back(block);
    blocks_.back().start = static_cast<std::uint32_t>(start);
    block_index_.emplace(static_cast<std::uint32_t>(start), blocks_.size() - 1);
    return blocks_.size() - 1;
}

Memory::Fault Memory::allocate(std::uint32_t cells, bool zero, bool array, std::int64_t& pointer) {
    const auto added = add_block(std::max<std::uint32_t>(1, cells), Block{0, cells, array, true, 0});
    if (!added) {
        return Fault::OutOfMemory;
    }
    const std::uint32_t start = blocks_[*added].start;
    if (zero) {
        std::fill(heap_init_.begin() + static_cast<std::ptrdiff_t>(start - kHeapBase), heap_init_.end(),
                  std::uint8_t{1});
    }
    pointer = PackedPointer::pack(start, start, start + cells);
    return Fault::None;
}

Memory::Fault Memory::release(std::uint32_t address, bool array) {
    if (address < kHeapBase) {
        return Fault::InvalidDelete;
    }
    auto it = block_index_.find(address);
    if (it == block_index_.end()) {
        return Fault::InvalidDelete;
    }
    Block& b = blocks_[it->second];
    if (b.capacity != 0) {
        return Fault::InvalidDelete;  // a variable of a thread
    }
    if (!b.alive) {
        return Fault::DoubleFree;
    }
    if (b.array != array) {
        return Fault::InvalidDelete;
    }
    b.alive = false;
    return Fault::None;
}

std::optional<std::uint32_t> Memory::block_cells(std::uint32_t address) const {
    auto it = block_index_.find(address);
    if (it == block_index_.end() || !blocks_[it->second].alive || blocks_[it->second].capacity != 0) {
        return std::nullopt;
    }
    return blocks_[it->second].cells;
}

std::size_t Memory::live_blocks() const noexcept {
    return static_cast<std::size_t>(
        std::count_if(blocks_.begin(), blocks_.end(), [](const Block& b) { return b.alive && b.capacity == 0; }));
}

}  // namespace cppi::detail
