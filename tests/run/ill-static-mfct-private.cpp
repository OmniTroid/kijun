// expect: ill-formed
// [class.access.general]/1: a private static member function called outside its class
class S { static int f() { return 1; } }; int main() { return S::f(); }
