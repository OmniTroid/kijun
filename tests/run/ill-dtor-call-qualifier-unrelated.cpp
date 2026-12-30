// expect: ill-formed
// [class.dtor]/16, [class.access.base]/6 (S61): a qualified destructor name of a class that is not the object's class nor a
// base class of it
struct S { S() {} ~S() {} };
struct T { T() {} ~T() {} };
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.T::~S(); return 0; }
