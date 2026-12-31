// expect: undefined
// [conv.array]/1 (S73; a bug since the first commit): a glvalue of type int[2] that designates an int object
// ([expr.static.cast]/12 leaves the pointer value unchanged): its result is not an object of a type similar to int[2]
using A = int[2];
int main() { int x = 3; A* pa = static_cast<A*>(static_cast<void*>(&x)); int* e = *pa; return e[0] - 3; }
