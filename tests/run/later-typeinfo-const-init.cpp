// expect: not in the reference yet
// [basic.start.static]/2, [exception]: std::bad_cast's default constructor is constexpr in the draft, so g
// is constant-initialized; the subset has no constexpr function (MODEL.md 14)
#include <typeinfo>
std::bad_cast g;
int main() { return 0; }
