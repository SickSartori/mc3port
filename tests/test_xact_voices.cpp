// The log says who holds XACT's voices when few stay free, not at every crash, which takes most of them for a moment.

#include "pc/xact_voices.h"
#include "test.h"

using namespace xport::pc;

int main() {
    uint64_t report_at = 0;
    CHECK(!voices_running_out(168, 1'000, report_at));
    CHECK(!voices_running_out(2, 2'000, report_at));  // a crash
    CHECK(!voices_running_out(2, 4'000, report_at));
    CHECK(!voices_running_out(41, 5'000, report_at));
    CHECK(!voices_running_out(40, 20'000, report_at));  // counted from here
    CHECK(!voices_running_out(0, 29'999, report_at));
    CHECK(voices_running_out(0, 30'000, report_at));
    CHECK(!voices_running_out(0, 329'999, report_at));
    CHECK(voices_running_out(0, 330'000, report_at));
    CHECK(!voices_running_out(41, 331'000, report_at));
    CHECK(!voices_running_out(0, 332'000, report_at));
    CHECK(voices_running_out(0, 342'000, report_at));
    return test_result();
}
