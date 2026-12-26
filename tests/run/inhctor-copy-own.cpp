// expect: exit 0
// [class.copy.ctor]/11 (note), [over.match.funcs.general]/9: a using-declaration naming B's constructors does not
// suppress D's implicit copy constructor, which copies the B subobject by B(const B&); the inherited B(const B&)
// is not a candidate for one argument
extern "C" int putchar(int);
struct B { int v; B(int x) : v(x) { } B(const B& o) : v(o.v + 10) { putchar('k'); } };
struct D : B { using B::B; };
int main() { D d(1); D e(d); D f = e; putchar('\n'); return f.v - 21; }
