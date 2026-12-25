// expect: undefined
// [basic.life]/7: a virtual function called for an object with static storage duration before its
// dynamic initialization ([basic.start.dynamic]), outside its lifetime and not under construction
struct B { B() {} virtual int f() { return 3; } };
struct S { static B b; };
int g() { return S::b.f(); }
int x = g();
B S::b;
int main() { return x; }
