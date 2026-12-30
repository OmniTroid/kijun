// expect: undefined
// [intro.object]/13, [class.prop]/8, [basic.life]/8 (S68): a member access through a pointer to a class that is not an
// implicit-lifetime class (a user-provided destructor) into storage operator new returned, where no new-expression created an
// object: implicit object creation creates no object of the class, so none is within its lifetime there
struct S { int a, b; ~S() {} };
int main() { S* s = static_cast<S*>(operator new(sizeof(S))); s->b = 2; int r = s->b; operator delete(s); return r - 2; }
