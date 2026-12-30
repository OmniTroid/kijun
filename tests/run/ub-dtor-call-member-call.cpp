// expect: undefined: a member function called for an object outside its lifetime [basic.life]/7
// [basic.life]/7 (S61): a member function called for an object whose lifetime an explicit destructor call ended
extern "C" int putchar(int);
struct S { int v = 1; int f() { return v; } };
int main() { S s; s.~S(); return s.f(); }
