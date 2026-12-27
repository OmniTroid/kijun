// [dcl.type.cv]/4, [basic.life]/2: the lifetime of the const aggregate `s` begins when its initialization is
// complete, so its member modified during the initialization of a later member is not a modification of a const
// object during its lifetime (MODEL.md 9.1 [I]); the constant expression is valid. GCC rejects it
// (catalogue entry const-aggregate-initialization-modification-constant).
struct S { int a; int b; };
constexpr int f() { const S s = {1, (const_cast<S&>(s).a = 5, 2)}; return s.a; }
static_assert(f() == 5);
int main() { return 0; }
