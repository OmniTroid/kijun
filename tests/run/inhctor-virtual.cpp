// expect: exit 0
// [class.cdtor]/4: during B's constructor, called as D's inherited constructor, the dynamic type is B, so f() calls
// B::f; once the initialization by the inherited constructor is complete ([class.inhctor.init]/3), D::f
extern "C" int putchar(int);
struct B { virtual char f() { return 'b'; } B(int) { putchar(f()); } };
struct D : B { using B::B; char f() override { return 'd'; } int m = (putchar(f()), 0); };
int main() { D d(1); putchar(d.f()); B& r = d; putchar(r.f()); putchar('\n'); return 0; }
