// expect: exit 0
// [dcl.pre]/13, [conv.general]/4: the constant-expression contextually converted to bool, narrowing allowed
// ([dcl.pre]/14's example `static_assert(sizeof(int[2]))`): integers, bool, an unscoped enumeration, floating
// point ([conv.bool]), a pointer (the address of an object is not null), the negation of a null pointer constant,
// a pointer to data member
enum E { e0, e1 };
int g;
struct S { int m; };
static_assert(2);
static_assert(true);
static_assert(e1);
static_assert(!e0);
static_assert(1.5);
static_assert(0.5 + 0.25 == 0.75);
static_assert(&g);
static_assert(!nullptr);
static_assert(&S::m);
static_assert('a' == 97);
static_assert(-1 < 0 && 3u > 2u);
static_assert(sizeof(S) == sizeof(int));
int main() { return 0; }
