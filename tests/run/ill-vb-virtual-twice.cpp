// expect: ill-formed
// [class.derived.general]/1: `virtual` at most once in a base-specifier
struct V { };
struct D : virtual public virtual V { };
int main() { D d; return 0; }
