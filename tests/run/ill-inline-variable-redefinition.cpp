// expect: ill-formed
// [basic.def.odr]/2: an inline variable is defined once in a translation unit
inline int v = 1;
inline int v;
int main() { return v; }
