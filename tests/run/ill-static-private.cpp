// expect: ill-formed
// [class.access.general]/1: a private static data member named outside its class
class S { static int n; }; int S::n = 1; int main() { return S::n; }
