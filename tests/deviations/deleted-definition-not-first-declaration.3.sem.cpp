// expect: ill-formed
// [dcl.fct.def.delete]/4: a deleted definition of a destructor outside its class is not its first declaration
struct S { ~S(); };
S::~S() = delete;
int main() { return 0; }
