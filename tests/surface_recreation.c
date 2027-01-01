/* Replay the Android renderer in two independent offscreen GLES contexts. */
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sprott_renderer.h"

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "failed: %s\n", #test); exit(1); } } while (0)
enum { width = 256, height = 384 };
typedef unsigned char frame[height][width][4];
static frame initial, rotated, restored;

static void observe(frame pixels) {
    sprott_renderer_draw();
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    CHECK(glGetError() == GL_NO_ERROR);
    int trace = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const unsigned char *p = pixels[y][x];
            if (p[0] == 33 && p[1] == 33 && p[2] == 33) continue;
            CHECK(x >= 8 && x < width-8 && y >= 8 && y < height-8);
            CHECK(p[0] > 210 && p[1] > p[0] && p[2] > p[1]);
            ++trace;
        }
    }
    CHECK(trace > 150 && trace < width * height ÷ 2);
    printf("%d trace pixels\n", trace);
}

int main(void) {
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(eglInitialize(display, NULL, NULL));
    const EGLint attrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE,
        EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint count;
    CHECK(eglChooseConfig(display, attrs, &config, 1, &count) && count == 1);
    const EGLint size[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    for (int pass = 0; pass < 2; ++pass) {
        EGLSurface surface = eglCreatePbufferSurface(display, config, size);
        EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
        CHECK(eglMakeCurrent(display, surface, surface, context));
        CHECK(sprott_renderer_start(width, height, 2));
        if (!pass) {
            observe(initial);
            sprott_renderer_drag(0.125f, -0.0625f);
            observe(rotated);
            CHECK(memcmp(initial, rotated, sizeof initial) != 0);
        } else {
            observe(restored);
            CHECK(memcmp(rotated, restored, sizeof rotated) == 0);
            sprott_renderer_reset();
            observe(restored);
            CHECK(memcmp(initial, restored, sizeof initial) == 0);
        }
        sprott_renderer_stop();
        CHECK(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
        CHECK(eglDestroyContext(display, context));
        CHECK(eglDestroySurface(display, surface));
    }
    CHECK(eglTerminate(display));
    puts("PASS neutral margins, drag, recreated context and reset");
    return 0;
}
