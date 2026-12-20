// Which software methods the game's Direct3D handler has code for (src/pc/software_method.h), with the kinds it sends
// and the argument that stopped the game in issue 47.

#include "pc/software_method.h"
#include "test.h"

using namespace xport::pc;

int main() {
    const uint32_t* table = kKnownSoftwareMethodTable;
    const auto known = [&](uint32_t argument) { return software_method_known(argument, table, kSoftwareMethodError); };
    CHECK(software_method_table_is_known(table));

    // The kinds with code, whatever the number in the upper bits (a fence's, a register's).
    for (uint32_t kind : {1u, 5u, 6u, 7u, 8u, 9u, 11u, 12u, 13u, 14u}) {
        CHECK(known(kind));
        CHECK(known(kind | 0x20));
        CHECK(known(kind | (0x1234u << 5)));
    }
    CHECK(known((0u << 5) | 8));  // what the game pushes after a surface change: (index << 5) | 8
    CHECK(known((1u << 5) | 8));
    CHECK(known(5));              // the fence wait's event

    // The kinds that lead to the error exit, and those outside the table.
    for (uint32_t kind : {0u, 2u, 3u, 4u, 10u, 15u, 16u, 31u}) {
        CHECK(!known(kind));
        CHECK(!known(kind | (0x1C0001u << 5)));
    }
    CHECK(!known(0x0038002A));  // issue 47, 29 November: kind 10, two 16-bit indices read as an argument

    // Another build of the library: its table is not judged.
    uint32_t other[kSoftwareMethodKinds];
    for (uint32_t i = 0; i < kSoftwareMethodKinds; ++i) other[i] = kKnownSoftwareMethodTable[i];
    CHECK(software_method_table_is_known(other));
    other[9] = 0x0041B800;
    CHECK(!software_method_table_is_known(other));
    other[9] = kKnownSoftwareMethodTable[9];
    other[4] = 0x0041B6D4;
    CHECK(!software_method_table_is_known(other));
    return test_result();
}
