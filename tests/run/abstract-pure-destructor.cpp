// expect: exit 0
// [class.dtor]/11: a pure virtual destructor, defined, called by the destructor of the derived
// class ([class.dtor]/13, [class.abstract]/2: as if with a qualified-id)
extern "C" int putchar(int);
struct A { virtual ~A() = 0; };
A::~A() { putchar('a'); }
struct B : A { ~B() { putchar('b'); } };
int main() { { B b; } putchar('\n'); return 0; }
