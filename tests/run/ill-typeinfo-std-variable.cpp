// expect: ill-formed
// [basic.scope.scope]/6: the header's namespace std and the program's variable std in the global scope
#include <typeinfo>
int std = 0;
int main() { return 0; }
