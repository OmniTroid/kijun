// expect: ill-formed
// [basic.scope.scope]/4: declarations of functions with the same parameter-type-list correspond and,
// in one scope, declare the same function ([basic.link]/8), whose declarations give it one type (/11)
int f(int);
long f(int);
int main() { return 0; }
