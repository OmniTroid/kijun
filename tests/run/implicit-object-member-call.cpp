// expect: exit 0
// [intro.object]/13 (S68): a member function call for, and a copy of, an implicitly created object of an aggregate class
struct S { int a; int f() const { return a + 1; } };
int main() { S* s = static_cast<S*>(operator new(sizeof(S))); s->a = 4; int r = s->f(); S t = *s; operator delete(s); return r + t.a - 9; }
