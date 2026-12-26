// expect: ill-formed
// [dcl.meaning.general]/3: int N::v = 1; with no declaration of v nominable in N
namespace N { }
int N::v = 1;
int main() { return 0; }
