// expect: undefined: indirection through a null pointer [expr.unary.op]/1
// [class.dtor]/16 (S61): an explicit destructor call through a null pointer value ("including when the destructor is invoked via a
// null pointer value"), here the indirection `(*p)` of `p->~S()`
extern "C" int putchar(int);
struct S { ~S() { putchar('s'); } };
int main() { S* p = nullptr; p->~S(); return 0; }
