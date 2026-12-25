// expect: exit 7
// [class.default.ctor]/2, [class.copy.ctor]/10, [class.copy.assign]/7: implicit special members
// deleted for an inaccessible or deleted one of the base class make no program ill-formed
// unless they are used ([dcl.fct.def.delete]/2)
class A { A() {} A(const A&) {} A& operator=(const A&) { return *this; } public: A(int) {} };
struct B : A { int b = 7; B() : A(0) {} };      // its copy constructor and assignment are deleted
struct C : A { };                               // and its default constructor
struct E { E() = delete; };
struct F : E { };
int main() { B b; return b.b; }
