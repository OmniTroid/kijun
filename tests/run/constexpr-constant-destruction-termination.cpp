// expect: exit 0
// [basic.start.term]/3: an object with static storage duration that has constant destruction is destroyed after every
// other object with static storage duration, so the destructor of `r`, constructed before `d` and so destroyed first by
// /4's order, reads `d` within its lifetime (S55: d's destructor runs at termination, once, last)
extern "C" int putchar(int);
struct D { int v; constexpr ~D() { v = 0; } };
struct R { ~R(); };
R r;
constexpr D d{5};
R::~R() { putchar('0' + d.v); }
int main() { return 0; }
