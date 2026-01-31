# Prerequisites
- CMake
- C++ Compiler (GCC, Clang, or MSVC)

# Building
# Unix/Linux/macOS (Bash)
1. `mkdir -p build && cd build`
2. `cmake ..`
3. `cmake --build .`
4. `./allreduce`

# Windows (CMD)
1. `if not exist build mkdir build`
2. `cd build`
3. `cmake ..`
4. `cmake --build .`
5. `Debug\allreduce.exe`

# Windows (PowerShell)
1. `mkdir build -ErrorAction SilentlyContinue`
2. `cd build`
3. `cmake ..`
4. `cmake --build .`
5. `.\Debug\allreduce.exe`
