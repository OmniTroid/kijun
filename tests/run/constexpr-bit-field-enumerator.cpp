// expect: exit 5
// [dcl.enum]/5: an enumerator's value a constant expression that reads a bit-field of a constexpr object (S49;
// before, called ill-formed)
struct S { int a; unsigned b : 3; };
constexpr S s{1, 5};
enum E { a = s.b, b = S{0, 13}.b };
static_assert(b == 5);
int main() { return a; }
