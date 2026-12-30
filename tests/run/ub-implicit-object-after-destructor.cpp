// expect: undefined
// [basic.life]/8, [class.dtor]/16 (S68): an access to a member of an implicitly created object after an explicit destructor call
// ended its lifetime
struct S { int a; };
int main() { S* s = static_cast<S*>(operator new(sizeof(S))); s->a = 3; s->~S(); int r = s->a; operator delete(s); return r - 3; }
