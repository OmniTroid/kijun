// expect: ill-formed
// [class.static.general]/2: static on the definition of a constructor outside its class
struct S { S(); };
static S::S() {}
int main() { return 0; }
