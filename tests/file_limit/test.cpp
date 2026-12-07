#include <fstream>
#include <string>

#include "check.h"
#include "temp_dir.hpp"
#include "util/file_limit.hpp"
#include "util/paths.hpp"

using file_limit::Read;

int main()
{
    TempDir tmp("file_limit");
    const std::string f = tmp.path() + "/a.json";
    std::string out = "stale";

    CHECK(file_limit::read_whole(f, 100, out) == Read::Unreadable);
    CHECK(out.empty());
    CHECK(file_limit::read_whole(tmp.path(), 100, out) == Read::Unreadable);   // a folder

    { std::ofstream(f) << std::string(100, 'x'); }
    CHECK(file_limit::read_whole(f, 100, out) == Read::Ok && out.size() == 100);
    CHECK(file_limit::read_whole(f, 99, out) == Read::TooBig && out.empty());
    CHECK(file_limit::read_whole(f, 0, out) == Read::TooBig);

    // Only its ".tmp" left (atomic_write stopped between remove and rename).
    CHECK(std::remove(f.c_str()) == 0);
    { std::ofstream(f + ".tmp") << "abc"; }
    CHECK(file_limit::read_whole(f, 10, out) == Read::Ok && out == "abc");
    CHECK(file_limit::read_whole(f, 2, out) == Read::TooBig);

    // A large sparse file is refused from its size, not read.
    const std::string big = tmp.path() + "/big";
    { std::ofstream o(big, std::ios::binary); o.seekp(64LL * 1024 * 1024); o.put('x'); }
    CHECK(file_limit::read_whole(big, 2 * 1024 * 1024, out) == Read::TooBig && out.empty());
    return CHECK_DONE("file_limit tests passed");
}
