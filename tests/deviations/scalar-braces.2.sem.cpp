// expect: ill-formed
// [dcl.init.list]/3: a scalar from an empty nested list
int main() { int x = {{}}; int* p{{{&x}}}; return *p; }
