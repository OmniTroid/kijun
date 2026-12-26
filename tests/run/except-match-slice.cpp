// expect: exit 7
// [except.handle]/15: `catch (B b)` copy-initializes b from the B subobject of the exception object
// (slicing, its copy constructor), `catch (B& b)` refers to that subobject, with the dynamic type.
extern "C" int putchar(int);
struct B { int k; B(int k) : k(k) {} B(const B& o) : k(o.k + 100) { putchar('c'); } virtual int v() { return 1; } virtual ~B() {} };
struct D : B { D() : B(5) {} D(const D& o) : B(o.k) { putchar('C'); } int v() { return 2; } };
int f() { try { throw D(); } catch (B b) { return b.k * 10 + b.v(); } }
int g() { try { throw D(); } catch (B& b) { return b.k * 10 + b.v(); } }
int main() { int a = f(); putchar('|'); int b = g(); return a == 1051 && b == 52 ? 7 : a % 256; }
