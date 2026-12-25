// expect: ill-formed
// [class.nest]/1: a nested class is named outside its class only with a qualified name
struct O { struct I { int v; }; };
int main() { I i{1}; return i.v; }
