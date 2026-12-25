// expect: ill-formed
// [class.access.base]/5: a private member type of the base class is not accessible in the derived class
class A { typedef int T; };
struct B : A { T x; };
int main() { return 0; }
