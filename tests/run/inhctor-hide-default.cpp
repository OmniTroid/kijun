// expect: exit 0
// [namespace.udecl]/11, [class.default.ctor]/1: the implicitly declared default constructor of D corresponds to
// B() and hides it, so default-initialization calls D's, which may call the protected B() for its base class
// subobject ([class.protected]/1); B() inherited would be accessible as if it constructed a B here
// ([namespace.udecl]/16), which it is not
extern "C" int putchar(int);
struct B { protected: B() { putchar('b'); } public: B(int) { putchar('i'); } };
struct D : B { using B::B; };
int main() { D d; D e(1); putchar('\n'); return 0; }
