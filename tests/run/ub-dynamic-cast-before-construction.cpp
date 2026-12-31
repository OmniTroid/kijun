// expect: undefined
// [basic.life]/7 (its footnote: before the dynamic initialization of an object with static storage duration): a dynamic_cast
// of a pointer to `b`, whose constructor has not begun, to its own class (S75)
struct B { B() {} int v = 1; };
int f();
int x = f();
B b;
int f() { B* p = dynamic_cast<B*>(&b); return p ? 0 : 1; }
int main() { return x; }
