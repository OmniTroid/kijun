// expect: exit 4
// [basic.start.static]/2: a static data member initialized by `&S::b`, a member of an anonymous union
// member, is constant-initialized, so `r`, whose dynamic initialization precedes its definition,
// reads it ([basic.start.dynamic]/3)
struct S { union { int a; int b; }; static int S::* p; };
int read() { S s; s.b = 4; return S::p ? s.*S::p : 9; }
int r = read();
int S::* S::p = &S::b;
int main() { return r; }
