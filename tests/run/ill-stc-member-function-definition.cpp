// expect: ill-formed
// [class.static.general]/2: static on the definition of a member function outside its class
struct S { static int f(); };
static int S::f() { return 1; }
int main() { return S::f(); }
