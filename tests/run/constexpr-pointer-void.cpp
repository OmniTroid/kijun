// expect: exit 0
// [expr.eq]/4, [basic.compound]/3: pointers converted to pointer to void compare equal if they represent the same
// address: an object and its first member, the end of a member and the next one; a member of a union and the union
constexpr int* dummy = nullptr;
struct S { int m; int n; } s;
union U { int a; char b; } u;
constexpr void* vs = &s;
constexpr void* vm = &s.m;
static_assert(vs == vm);
static_assert(&s.m + 1 == &s.n);
static_assert((void*)&u.a == (void*)&u.b);
int main() { return dummy != nullptr; }
