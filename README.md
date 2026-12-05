# Arena Allocator and Priority-Based Memory Pool

A C systems programming project that demonstrates arena-based memory allocation,
alignment, checkpoints, and priority-based fixed-size memory pools.

## Project Overview

The Arena Allocator reserves one large memory block and serves allocations from
that block. Each allocation advances an offset inside the block. The allocator
does not free individual arena allocations; call `arena_reset` to reuse the
whole arena, or `arena_destroy` to release it.

The Priority-Based Memory Pool manages fixed-size blocks grouped into low,
medium, and high priority tiers. A larger priority number represents a higher
priority.

## Features

### Arena Allocator

- Allocate memory with a requested power-of-two alignment.
- Reject zero-sized, invalid-alignment, and out-of-capacity requests.
- Track used and remaining capacity.
- Reset the arena for reuse.
- Release the arena's backing memory.
- Save an allocation position with `arena_mark`.
- Return to a saved position with `arena_rewind`.

### Priority-Based Memory Pool

- Manage fixed-size memory blocks.
- Support priorities from `1` to `10`:
  - `1` to `3`: low
  - `4` to `7`: medium
  - `8` to `10`: high
- Keep blocks reserved for their original priority tier.
- Allow medium-priority requests to use free low-tier blocks.
- Allow high-priority requests to use free blocks from any tier.
- Return allocated blocks to the pool with `priority_pool_free`.

### GUI

The Windows GUI provides controls for:

- Entering an allocation size and alignment for the Arena.
- Allocating memory from the Arena.
- Saving and restoring an Arena mark.
- Resetting the Arena.
- Entering a priority and allocating a pool block.
- Freeing the most recently allocated pool block.
- Viewing Arena usage and available priority-pool blocks.

### Benchmark

`benchmark.c` compares a batch of Arena allocations with a batch of
`malloc` allocations followed by `free`.

Benchmark results depend on the computer, compiler, and current system load.
They are measurements from this program, not a universal performance guarantee.

## Project Files

- `arena.h` - Arena types and public function declarations
- `arena.c` - Arena allocator implementation
- `priority_pool.h` - Priority pool types and public function declarations
- `priority_pool.c` - Priority pool implementation
- `main.c` - Console demonstration of the Arena and priority pool
- `test_arena.c` - Tests for allocator behavior
- `benchmark.c` - Arena and `malloc/free` benchmark
- `gui.c` - Windows graphical interface
- `.gitignore` - Excludes generated executable and object files

## Requirements

- GCC with C11 support
- Windows for the Win32 GUI
- No additional libraries are required for the console programs

## Build and Run

Run these commands from the project directory in PowerShell.

If GCC is not on the current terminal's `PATH`, add the MSYS2 UCRT64 compiler
directory for this terminal:

```powershell
$env:Path = $env:Path + ';D:\ucrt64\bin'
```

### Console Demonstration

```powershell
gcc -std=c11 -Wall -Wextra -pedantic main.c arena.c priority_pool.c -o arena.exe
.\arena.exe
```

### Tests

```powershell
gcc -std=c11 -Wall -Wextra -pedantic test_arena.c arena.c priority_pool.c -o test_arena.exe
.\test_arena.exe
```

### GUI

```powershell
gcc -std=c11 -Wall -Wextra -pedantic -mwindows gui.c arena.c priority_pool.c -o arena_gui.exe
.\arena_gui.exe
```

### Benchmark

```powershell
gcc -std=c11 -Wall -Wextra -pedantic benchmark.c arena.c -o benchmark.exe
.\benchmark.exe
```

## How the Arena Works

The Arena stores a byte buffer, its total capacity, and an offset pointing to
the next available position.

For each allocation, the allocator:

1. Checks the request and alignment.
2. Calculates padding so the returned address meets the requested alignment.
3. Checks that the allocation fits in the remaining capacity.
4. Advances the offset and returns the allocated address.

`arena_mark` records the current offset. `arena_rewind` restores an earlier
saved offset, making later allocations available for reuse. `arena_reset` sets
the offset to zero. `arena_destroy` releases the backing buffer.

## How the Priority Pool Works

The pool divides its fixed-size blocks into low, medium, and high tiers. Each
tier has its own free list.

A priority request first tries to use the free list assigned to its tier.
Medium-priority requests may fall back to low-tier blocks. High-priority
requests may fall back to medium- or low-tier blocks. Low-priority requests
cannot consume medium- or high-tier blocks.

When a block is freed, it returns to the tier where it originally belonged.

## Limitations

- Arena allocations cannot be freed individually.
- `arena_rewind` can only restore a mark belonging to the same Arena and cannot
  move the allocation offset forward.
- The priority pool uses blocks of one configured size.
- The GUI uses the Windows API and is intended for Windows.

## Latest Updates

- Added Arena checkpoints with `arena_mark` and `arena_rewind`.
- Added a priority-based fixed-size memory pool.
- Added a GUI for Arena and priority-pool operations.
- Added tests for allocation, alignment, capacity, reset, checkpoints, and
  priority handling.
- Added a benchmark comparing Arena allocation with `malloc/free`.