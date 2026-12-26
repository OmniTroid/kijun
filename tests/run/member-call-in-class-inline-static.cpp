// expect: exit 7
// [class.static.data]/4, [over.call.func]/3, [basic.start.dynamic]/3: an inline static data member
// initialized by calls of a static member function declared before it, `f()` and `S::f()`, in the
// member-specification of S; dynamic initialization, run in order once S is complete
extern "C" int putchar(int);
struct S { static int f() { putchar('f'); return 3; } static inline int x = f(); static inline int y = S::f() + 1; };
int main() { putchar('\n'); return S::x + S::y; }
