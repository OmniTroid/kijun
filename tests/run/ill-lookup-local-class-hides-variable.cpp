// expect: ill-formed
// [basic.lookup.unqual]: in the block, the local class T hides the namespace variable T, so `T + 1`
// does not add to the variable.
int T = 5;
int main() { struct T { int v; }; return T + 1; }
