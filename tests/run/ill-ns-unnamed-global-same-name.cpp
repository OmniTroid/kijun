// expect: ill-formed
// [namespace.unnamed]/1, [basic.lookup.unqual]/2: at the use, x is the global x or the unnamed
// namespace's, both found by the search of the global scope ([basic.lookup.general]/1)
int x = 1;
namespace { int x = 2; }
int main() { return x; }
