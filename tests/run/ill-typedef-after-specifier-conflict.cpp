// expect: ill-formed
// [basic.scope.scope]/4, /6: `int typedef I;` declares a typedef-name that conflicts with a variable of its name
int typedef I;
int I;
int main() { return 0; }
