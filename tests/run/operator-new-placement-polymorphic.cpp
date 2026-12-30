// expect: exit 7
// [class.virtual]/2, [class.dtor]/16 (S67): a polymorphic object a placement new-expression created in storage operator new
// returned, its virtual call and its virtual destructor called through a base class pointer
#include <new>
extern "C" int putchar(int);
struct B { virtual int f() { return 1; } virtual ~B() { putchar('B'); } };
struct D : B { int f() override { return 7; } ~D() { putchar('D'); } };
int main() { void* p = operator new(sizeof(D)); B* q = new (p) D; int r = q->f(); q->~B(); operator delete(p); return r; }
