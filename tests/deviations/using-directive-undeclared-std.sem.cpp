// expect: ill-formed
// [namespace.udir]/1, [basic.lookup.udir]/1, [basic.lookup.general]/1: the namespace-name of a
// using-directive must be found; no namespace std is declared (no header is included, and the
// implicit declarations of [basic.stc.dynamic.general]/2 do not introduce std: its note, referring to
// std is ill-formed unless a header or module declares it)
using namespace std;
int main() { return 0; }
