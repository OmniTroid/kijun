// expect: ill-formed
// [dcl.meaning.general]/3, [basic.scope.scope]/7: a qualified declarator-id corresponds to declarations
// nominable in the namespace; one that inhabits a block scope is not ([dcl.meaning.general]/3's
// example: r cannot be declared by qualified-id)
namespace X { int p() { int r(); return r(); } }
int X::r() { return 1; }
int main() { return X::p(); }
