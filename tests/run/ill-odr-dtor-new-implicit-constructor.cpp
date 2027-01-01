// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/9, [class.default.ctor]/4: new T odr-uses T's implicit default constructor, whose definition potentially
// invokes ~S ([class.base.init]/14), which is not defined ([basic.def.odr]/12; S89)
struct S { ~S(); };
struct T { S s; };
int main() { T* p = new T; return p ? 0 : 1; }
