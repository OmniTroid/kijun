// expect: ill-formed
// [class.dtor]/14, [class.access.base]/5 (S61): an explicit call of a private destructor from outside its class is ill-formed
class S { ~S() {} public: S() {} };
union U { S s; int i; U() : i(0) {} ~U() {} };
int main() { U u; u.s.~S(); return 0; }
