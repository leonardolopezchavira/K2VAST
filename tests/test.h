#pragma once
#include <cstdio>
#include <sstream>
#include <string>
inline int failures = 0;
template <class A, class B> void same(const char* name, const A& a, const B& b) { std::ostringstream x, y; x << a; y << b; bool good = x.str() == y.str(); printf("%s %s%s\n", good ? "  ok  " : "  FAIL", name, good ? "" : (": " + x.str() + " is not " + y.str()).c_str()); failures += !good; }
inline void ok(const char* name, bool good, const std::string& info = "") { printf("%s %s%s\n", good ? "  ok  " : "  FAIL", name, good || info.empty() ? "" : (": " + info).c_str()); failures += !good; }
