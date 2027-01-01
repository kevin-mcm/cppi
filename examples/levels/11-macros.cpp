// Macros are replaced in the text of the program before it is compiled.
#include <cassert>
#define ROWS 3
#define REPEAT(times) for (int i = 0; i < (times); ++i)

#if __cplusplus < 201103L
#error This program needs C++11
#endif

int harvested = 0;
REPEAT(ROWS) {
    if (harvest()) {
        ++harvested;
    }
    move(East);
}
assert(harvested <= ROWS);
