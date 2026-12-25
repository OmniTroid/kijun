// [cpp.subst]/4: ## at the beginning of a __VA_OPT__ group
#define H1(X, ...) X __VA_OPT__(##) __VA_ARGS__
