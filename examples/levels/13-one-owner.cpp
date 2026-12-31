// The barn owns its hay: it can be moved to another barn, not copied.
#include <memory>

struct Barn {
    std::unique_ptr<int> hay;
};

Barn first;
first.hay = std::make_unique<int>(7);
Barn second = std::move(first);
Barn third = second;
