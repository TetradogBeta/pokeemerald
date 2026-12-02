/*
 * Shim LD_PRELOAD para el E2E de pokeemerald.
 *
 * Inyecta eventos de teclado SDL en el frontend de mGBA para poder dirigir el
 * juego de forma automatica (y hacer capturas con F12, que es el atajo que usa
 * mGBA para guardar un screenshot del framebuffer).
 *
 * Permite ejecutar el E2E en modo headless:
 *   SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
 *   LD_PRELOAD=./sdl_shim.so E2E_SCRIPT=script.e2e mgba -1 pokeemerald.gba
 *
 * Formato del script (una instruccion por linea, tiempos en ms):
 *   wait <ms>          espera
 *   key <NOMBRE> <ms>  mantiene la tecla <ms> milisegundos
 *   shot                guarda una captura (F12)
 *
 * Teclas: A B SELECT START UP DOWN LEFT RIGHT L R  (F12 = captura)
 */

#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_STEPS 1024

enum {
	STEP_WAIT = 0,
	STEP_KEY,
	STEP_SHOT,
};

struct Step {
	int type;
	long delayMs;
	long holdMs;
	SDL_Keycode key;
	char name[64];
};

static struct Step sSteps[MAX_STEPS];
static int sStepCount = 0;

static const struct {
	const char* name;
	SDL_Keycode key;
} sKeys[] = {
	{ "A", SDLK_x },
	{ "B", SDLK_z },
	{ "SELECT", SDLK_BACKSPACE },
	{ "START", SDLK_RETURN },
	{ "UP", SDLK_UP },
	{ "DOWN", SDLK_DOWN },
	{ "LEFT", SDLK_LEFT },
	{ "RIGHT", SDLK_RIGHT },
	{ "L", SDLK_a },
	{ "R", SDLK_s },
	{ "F12", SDLK_F12 },
};

static SDL_Keycode lookupKey(const char* name)
{
	size_t i;

	for (i = 0; i < sizeof(sKeys) / sizeof(sKeys[0]); i++)
	{
		if (strcmp(name, sKeys[i].name) == 0)
			return sKeys[i].key;
	}
	return SDLK_UNKNOWN;
}

static void sleepMs(long ms)
{
	struct timespec ts;

	if (ms <= 0)
		return;
	ts.tv_sec = ms / 1000;
	ts.tv_nsec = (ms % 1000) * 1000000L;
	nanosleep(&ts, NULL);
}

static void pushKey(SDL_Keycode key, int down)
{
	SDL_Event event;
	SDL_Window* focus = SDL_GetKeyboardFocus();

	SDL_memset(&event, 0, sizeof(event));
	event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	event.key.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
	event.key.repeat = 0;
	event.key.keysym.sym = key;
	event.key.keysym.mod = KMOD_NONE;
	event.key.timestamp = SDL_GetTicks();
	if (focus) {
		event.key.windowID = SDL_GetWindowID(focus);
	}
	SDL_PushEvent(&event);
}

static void releaseKey(SDL_Keycode key)
{
	/* Repetimos la liberacion: si un keyup se pierde, la tecla se quedaria
	 * "pulsada" y el siguiente JOY_NEW no se detectaria. */
	int i;

	for (i = 0; i < 3; i++) {
		pushKey(key, 0);
		sleepMs(30);
	}
}


/* mGBA guarda las capturas con nombre automatico (<rom>-N.png). Este helper
 * renombra la captura recien creada al nombre que pide el guion, para que el
 * runner no tenga que adivinar el orden. */
static int findLatestPng(const char* dir, char* out, size_t outLen)
{
	DIR* d;
	struct dirent* entry;
	time_t newestTime = 0;
	char path[2048];

	if (!dir)
		return 0;

	d = opendir(dir);
	if (!d)
		return 0;

	out[0] = '\0';
	while ((entry = readdir(d)) != NULL)
	{
		size_t len = strlen(entry->d_name);
		struct stat st;

		if (len < 5 || strcmp(entry->d_name + len - 4, ".png") != 0)
			continue;
		snprintf(path, sizeof(path), "%s/%s", dir, entry->d_name);
		if (stat(path, &st) != 0)
			continue;
		if (out[0] == '\0' || st.st_mtime > newestTime)
		{
			newestTime = st.st_mtime;
			snprintf(out, outLen, "%s", path);
		}
	}
	closedir(d);
	return out[0] != '\0';
}

static void renameLatestShot(const char* name)
{
	const char* shotDir = getenv("E2E_SHOT_DIR");
	const char* romPath = getenv("E2E_ROM");
	char romDir[1024];
	char newest[2048];
	char target[2048];

	if (!shotDir || !name)
		return;

	/* mGBA guarda las capturas junto a la ROM; primero miramos ahi. */
	if (romPath)
	{
		const char* slash = strrchr(romPath, '/');
		if (slash)
		{
			size_t n = (size_t) (slash - romPath);
			if (n >= sizeof(romDir))
				n = sizeof(romDir) - 1;
			memcpy(romDir, romPath, n);
			romDir[n] = '\0';
			if (findLatestPng(romDir, newest, sizeof(newest)))
			{
				snprintf(target, sizeof(target), "%s/%s.png", shotDir, name);
				if (rename(newest, target) == 0)
				{
					fprintf(stderr, "[e2e-shim] captura guardada: %s\n", target);
					return;
				}
			}
		}
	}

	/* Si no, quizas ya estan en el directorio de destino. */
	if (findLatestPng(shotDir, newest, sizeof(newest)))
	{
		snprintf(target, sizeof(target), "%s/%s.png", shotDir, name);
		if (rename(newest, target) == 0)
			fprintf(stderr, "[e2e-shim] captura guardada: %s\n", target);
	}
}

static void* scriptThread(void* arg)
{
	int i;

	(void) arg;
	/* Damos tiempo a que el frontend inicialice SDL y cargue la ROM. */
	sleepMs(500);

	for (i = 0; i < sStepCount; i++)
	{
		struct Step* step = &sSteps[i];

		sleepMs(step->delayMs);

		switch (step->type)
		{
			case STEP_WAIT:
				break;
			case STEP_KEY:
				pushKey(step->key, 1);
				sleepMs(step->holdMs);
				releaseKey(step->key);
				break;
			case STEP_SHOT:
				/* F12 = screenshot en mGBA */
				pushKey(SDLK_F12, 1);
				sleepMs(50);
				pushKey(SDLK_F12, 0);
				sleepMs(400);
				renameLatestShot(step->name);
				break;
		}
	}
	return NULL;
}

__attribute__((constructor)) static void shimInit(void)
{
	const char* path = getenv("E2E_SCRIPT");
	FILE* f;
	char line[256];
	pthread_t thread;

	if (!path)
		return;

	f = fopen(path, "r");
	if (!f)
	{
		fprintf(stderr, "[e2e-shim] no se pudo abrir el script %s\n", path);
		return;
	}

	while (fgets(line, sizeof(line), f) && sStepCount < MAX_STEPS)
	{
		char* command;
		char* arg1;
		char* arg2;
		char* saveptr = NULL;
		struct Step* step;

		command = strtok_r(line, " \t\r\n", &saveptr);
		if (!command || command[0] == '#')
			continue;

		arg1 = strtok_r(NULL, " \t\r\n", &saveptr);
		arg2 = strtok_r(NULL, " \t\r\n", &saveptr);

		step = &sSteps[sStepCount];
		memset(step, 0, sizeof(*step));

		if (strcmp(command, "wait") == 0)
		{
			step->type = STEP_WAIT;
			step->delayMs = arg1 ? atol(arg1) : 0;
		}
		else if (strcmp(command, "key") == 0)
		{
			step->type = STEP_KEY;
			step->key = lookupKey(arg1 ? arg1 : "");
			step->holdMs = arg2 ? atol(arg2) : 100;
			if (step->key == SDLK_UNKNOWN)
			{
				fprintf(stderr, "[e2e-shim] tecla desconocida: %s\n", arg1 ? arg1 : "");
				continue;
			}
		}
		else if (strcmp(command, "shot") == 0)
		{
			step->type = STEP_SHOT;
			step->delayMs = arg1 ? atol(arg1) : 0;
			snprintf(step->name, sizeof(step->name), "%s", arg1 ? arg1 : "shot");
		}
		else
		{
			fprintf(stderr, "[e2e-shim] instruccion desconocida: %s\n", command);
			continue;
		}
		sStepCount++;
	}
	fclose(f);

	if (sStepCount && pthread_create(&thread, NULL, scriptThread, NULL) == 0)
		pthread_detach(thread);
}
