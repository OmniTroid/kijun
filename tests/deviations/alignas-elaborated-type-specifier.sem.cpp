// expect: ill-formed
// [dcl.type.elab]/3: an elaborated-type-specifier other than `class-key attribute-specifier-seq identifier ;` has no
// attribute-specifier-seq
struct alignas(8) S* p;
int main() { return 0; }
