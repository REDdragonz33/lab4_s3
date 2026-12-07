#ifndef LAB4_Z2_V22_EGE_H
#define LAB4_Z2_V22_EGE_H

#include <cstdint>
#include <string>

void egeFile(const std::string& path, int size, int workers);
void egeGenerate(int size, int workers, std::int64_t seed);

#endif
