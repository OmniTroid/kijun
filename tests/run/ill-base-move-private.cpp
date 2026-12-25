// expect: ill-formed
// [class.copy.assign]/7: the implicit move assignment operator is deleted, the base class assignment operator being private
class A { A& operator=(const A&) { return *this; } public: A() {} }; struct B : A { }; B f() { return B(); } int main() { B b; b = f(); return 0; }
