#define f(fmt, ...) g(fmt, ## __VA_ARGS__)
f(a)
