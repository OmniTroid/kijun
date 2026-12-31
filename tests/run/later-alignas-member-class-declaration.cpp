// expect: not in the reference yet: line 3: an alignment-specifier in a declaration of a member class that is not its definition is not in the reference yet
// [dcl.align]/6, [dcl.type.elab]/2 (S77): a member class declared with an alignment-specifier, defined later
struct T { struct alignas(8) S; struct alignas(8) S { char c; }; };
int main() { return sizeof(T::S) - 8; }
