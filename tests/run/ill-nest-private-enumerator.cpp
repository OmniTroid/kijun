// expect: ill-formed
// [class.access.general]/1: a private enumerator named outside its class
class A { enum { X = 1 }; }; int main() { return A::X; }
