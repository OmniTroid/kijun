// expect: exit 5
// [except.ctor]/2, [class.cdtor]/4: an object destroyed by unwinding calls a virtual function from its
// destructor, through itself, during its destruction: the destructor's class's final overrider runs.
extern "C" int putchar(int);
struct B { virtual void f() { putchar('B'); } virtual ~B() { f(); } };
struct D : B { void f() { putchar('D'); } ~D() { f(); } };
int main() { try { D d; throw 5; } catch (int e) { return e; } return 0; }
