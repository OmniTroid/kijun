// expect: ill-formed (no diagnostic required)
// [class.base.init]/14: the definition of the non-delegating constructor T() potentially invokes ~S, odr-used ([basic.def.odr]/9),
// whether or not T() is called; ~S is not defined ([basic.def.odr]/12; S89)
struct S { ~S(); };
struct T { S s; T() {} };
int main() { return 0; }
