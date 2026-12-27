// expect: ill-formed
// [basic.def.odr]/13: a definition of an inline function odr-used shall be reachable from the end of the definition domain (diagnosable)
inline int g();
int main() { return g(); }
