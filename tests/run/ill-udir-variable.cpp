// expect: ill-formed
// [basic.lookup.udir]/1: only namespace names are considered; v is a variable, and no namespace v
// is declared
int v;
using namespace v;
int main() { return 0; }
