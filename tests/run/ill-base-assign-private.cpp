// expect: ill-formed
// [class.copy.assign]/7: the implicit copy assignment operator is deleted, the base class one being private
class A { A& operator=(const A&) { return *this; } public: A() {} }; struct B : A { }; int main() { B b, c; b = c; return 0; }
