// expect: not in the reference yet
// [dcl.pre]/13, [dcl.constexpr]/4: the constant evaluation of a call of a constexpr function (S51: stops, never ill-formed)
constexpr int f() { return 3; }
static_assert(f() == 3);
int main() { return 0; }
