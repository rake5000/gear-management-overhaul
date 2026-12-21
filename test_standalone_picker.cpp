#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <vector>
#include "standalone_picker/core/scroll.h"

int main()
{
    assert(scroll::Columns(808, 264, 8) == 3);
    assert(scroll::Columns(548, 268, 8) == 2);
    struct Row { bool header; };
    const std::vector<Row> rows{{true}, {false}, {false}, {true}, {false}, {true}, {true}, {false}};
    assert(scroll::Stop(rows, 0) == 1);
    assert(scroll::Step(rows, 1, 1) == 2);
    assert(scroll::Step(rows, 2, 1) == 4);
    assert(scroll::Step(rows, 4, 1) == 5); // collapsed group is a real stop
    assert(scroll::Step(rows, 5, 1) == 7);
    assert(scroll::Step(rows, 7, -1) == 5);
    assert(scroll::Step(rows, 7, 1) == 7);
    std::puts("PASS: standalone picker columns and single-row scrolling.");
}
