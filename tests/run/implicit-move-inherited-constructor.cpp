// expect: exit 0
// [class.copy.ctor]/11's note, [over.match.funcs.general]/9 (S91): `using B::B;` does not suppress the implicit move
// constructor of `S`, which moves the base class subobject by `B(B&&)`
extern "C" int putchar(int);
struct B { int v = 1; B() {} B(const B& o) : v(o.v) { putchar(67); } B(B&& o) : v(o.v) { putchar(77); } B(int x) : v(x) {} };
struct S : B { using B::B; };
int main() { S a(3); S b = static_cast<S&&>(a); putchar(10); return b.v - 3; }
