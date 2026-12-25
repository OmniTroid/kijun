// expect: undefined: use of an object outside its lifetime [basic.life]
int& local() { int x = 3; return x; }
int main() { return local(); }
