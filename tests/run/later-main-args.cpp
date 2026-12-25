// expect: not in the reference yet
// [basic.start.main]/2: `main` with parameters
int main(int argc, char** argv) { return argc - 1 + (argv != nullptr) - 1; }
