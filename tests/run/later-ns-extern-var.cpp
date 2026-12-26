// expect: not in the reference yet
// [dcl.meaning.general]/3: a variable of a namespace declared by an extern declaration and defined
// by a qualified declarator-id; extern declarations are not in the reference yet
namespace N { extern int v; }
int N::v = 1;
int main() { return N::v - 1; }
