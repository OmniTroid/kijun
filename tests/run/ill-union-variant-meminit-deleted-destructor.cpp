// expect: ill-formed
// [class.base.init]/14, [except.ctor]/3 (S60, MODEL.md 14 [I]): a non-delegating constructor potentially invokes the
// destructor of the variant member its mem-initializer nominates, which is known to be initialized
struct D { ~D() = delete; };
union U { D d; int i; U() : d() {} ~U() {} };
int main() { U u; return 0; }
