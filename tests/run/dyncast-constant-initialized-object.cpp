// expect: exit 0
// [basic.start.static]/2, [class.default.ctor]/4: d's implicit default constructor is constexpr, so d is
// constant-initialized and within its lifetime when q's dynamic initialization casts a pointer to it
// ([expr.dynamic.cast]/8)
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct D : A { };
void* f();
void* q = f();
D d;
void* f() { return dynamic_cast<void*>(static_cast<A*>(&d)); }
int main() { putchar(q == &d ? 'y' : 'n'); putchar('\n'); return 0; }
