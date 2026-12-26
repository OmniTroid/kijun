// expect: ill-formed
// [basic.scope.scope]/4, /6: a typedef-name and a variable of its name correspond (a type alias is not
// exempt) and denote different entities, so they conflict
typedef int x;
int x;
int main() { return 0; }
