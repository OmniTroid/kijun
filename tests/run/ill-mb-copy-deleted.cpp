// expect: ill-formed
// [class.copy.ctor]/10: the implicit copy constructor of C is deleted, the copy constructor of its
// second base class being inaccessible
struct A { };
class B { B(const B&) { } public: B() { } };
struct C : A, B { };
int main() { C c; C d = c; return 0; }
