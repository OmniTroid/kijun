// expect: ill-formed
// [basic.scope.scope]/4, /6: a variable declared after a function of the same name in the same
// scope corresponds to it and denotes another entity
int f(); int f = 3;
int main() { return 0; }
