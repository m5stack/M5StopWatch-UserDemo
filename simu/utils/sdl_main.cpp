// https://github.com/m5stack/M5GFX/blob/master/examples/PlatformIO_SDL/src/sdl_main.cpp
#include <M5GFX.h>
#if defined(SDL_h_)
#include <string_view>

void setup(void);
void loop(void);
namespace display_probe {
int RunSdl(bool* running);
}

__attribute__((weak)) int user_func(bool* running)
{
    setup();
    do {
        loop();
    } while (*running);
    return 0;
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--display-probe") {
        return lgfx::Panel_sdl::main(display_probe::RunSdl, 128);
    }

    // The second argument is effective for step execution with breakpoints.
    // You can specify the time in milliseconds to perform slow execution that ensures screen updates.
    return lgfx::Panel_sdl::main(user_func, 128);
}

#endif
