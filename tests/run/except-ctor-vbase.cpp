// expect: exit 1
// [except.ctor]/3 and its note: the virtual base class subobjects of a complete object whose initialization
// completed are destroyed too, after the others, in the reverse order of the completion of their initialization.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { if (c == 'x') throw 1; putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct V : T { V() : T('v') {} };
struct A : virtual V { T a; A() : a('a') {} };
struct B : virtual V { T b; B() : b('b') {} };
struct D : A, B { T x; D() : x('x') {} };
int main() { try { D d; } catch (int e) { putchar('!'); return e; } return 0; }
