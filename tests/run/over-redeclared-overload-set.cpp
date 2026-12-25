// expect: exit 3
// [basic.scope.scope]/4, [basic.link]/8: the second declaration of g(int) declares the same
// function; [over.call.func]/3: the candidates are the functions lookup finds, both overloads.
int g(int);
int g(int a) { return a + 1; }
int g(double);
int main() { return g(2); }
