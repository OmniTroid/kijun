// expect: exit 3
// [except.ctor]/3, [class.cdtor]/4: during the unwinding of D's construction its base class subobject B is
// destroyed by B's destructor, whose virtual call goes to B's overrider: the records of the dynamic type are
// set as in any destruction.
extern "C" int putchar(int);
struct B { virtual void f() { putchar('B'); } ~B() { f(); } };
struct T { T() { throw 3; } };
struct D : B { T t; void f() { putchar('D'); } };
int main() { try { D d; } catch (int e) { return e; } return 0; }
