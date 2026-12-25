// expect: exit 0
// [class.dtor]/13, [class.cdtor]/4: C's implicit destructor runs B's, which overrides the virtual
// destructor of A ([class.virtual]/2) and is virtual without `virtual`; each destructor body calls the
// final overrider in its own class; the elements of an array are destroyed last first
extern "C" int putchar(int);
struct A { virtual void f() { putchar(65); } virtual ~A() { f(); } };
struct B : A { void f() override { putchar(66); } ~B() override { f(); } };
struct C : B { };
int main() { { C c; A& a = c; a.f(); } { B b[2]; } putchar(10); return 0; }
