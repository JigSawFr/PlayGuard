#include <cstring>
#include <string>

#include "check.h"
#include "util/doc_buffer.hpp"

// A builder that needs `need` bytes (the text and its terminator), like the
// bl_json writers: 0 when the buffer is too small.
static std::size_t fill(const std::string& text, char* out, std::size_t cap)
{
    if (text.size() + 1 > cap) return 0;
    std::memcpy(out, text.data(), text.size());
    return text.size();
}

int main()
{
    int calls = 0;
    const std::string small(10, 'a'), big(5000, 'b');
    CHECK(doc_buffer::build_sized("t", 4096, 1 << 20, [&](char* o, std::size_t c) { calls++; return fill(small, o, c); }) == small);
    CHECK(calls == 1);

    // Too big for the first guess: tried again, whole, not cut and not empty.
    calls = 0;
    const std::string got = doc_buffer::build_sized("t", 4096, 1 << 20, [&](char* o, std::size_t c) { calls++; return fill(big, o, c); });
    CHECK(got == big && calls == 2);

    // Past the limit: empty, after trying the limit itself.
    std::size_t last = 0;
    const std::string none = doc_buffer::build_sized("t", 1000, 3000, [&](char* o, std::size_t c) { last = c; return fill(big, o, c); });
    CHECK(none.empty() && last == 3000);

    // Exactly the limit minus nothing: a document of limit - 1 bytes fits.
    const std::string edge(2999, 'c');
    CHECK(doc_buffer::build_sized("t", 1000, 3000, [&](char* o, std::size_t c) { return fill(edge, o, c); }) == edge);

    // A builder that always fails (an error, not a size): bounded, empty.
    calls = 0;
    CHECK(doc_buffer::build_sized("t", 4096, 1 << 16, [&](char*, std::size_t) { calls++; return std::size_t{ 0 }; }).empty());
    CHECK(calls == 5);   // 4096, 8192, 16384, 32768, 65536
    // A tiny first guess is raised to a usable one.
    CHECK(doc_buffer::build_sized("t", 0, 1 << 10, [&](char* o, std::size_t c) { return fill("x", o, c); }) == "x");
    return CHECK_DONE("doc_buffer tests passed");
}
