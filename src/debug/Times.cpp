// Times.cpp -- see Times.h. Not in the original.
//
// The file has one table for the races and one for all else, which is the start, the menus and the loading. Each line is a part of the
// line above it with less indentation; what no part accounts for is the difference. The longest pictures come last, each with its parts:
// they show what makes a race stutter. A renderer may also say how much memory it holds on the graphics card. One line for each race then
// tells what was used at its end, which shows whether anything is never given back.
#include "Times.h"
#include "CmdLine.h"
#include "PlatformTime.h"
#include "Random.h"
#include "SubFrame.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

struct sTimedPart {
    const char         *name;
    int                 parent;         // -1: none
    unsigned long long  count, sum, longest;
    unsigned long long  inPicture;      // since the last picture began
};

struct sCardPart {
    const char *name;
    unsigned    count;
    double      sum, longest;           // milliseconds
};

struct sMemoryPart {
    const char        *name;
    unsigned long long used, taken, mostUsed, mostTaken;        // bytes, the first two after the last picture
};

struct sLongPicture {
    unsigned int                    number;
    unsigned long long              time;
    std::vector<unsigned long long> parts;      // as in sTimedPhase
};

struct sTimedPhase {
    const char             *name;
    std::vector<sTimedPart> parts;
    unsigned long long      time;
    unsigned int            steps, pictures;
    std::vector<sLongPicture> longest;          // the longest first
    std::vector<sCardPart>  card;               // in the order they came
    std::vector<sMemoryPart> memory;
};

struct sRunning {
    int                part;
    unsigned long long start;
};

static char sFileName[260];

static bool FindFileName()
{
    return CmdLine_HasArg("/times") && CmdLine_GetArgValue("/times", sFileName, sizeof(sFileName));
}

struct cTimes {
    sTimedPhase           phases[2] = { { "Start, menus and loading", {}, 0, 0, 0, {}, {}, {} }, { "Races", {}, 0, 0, 0, {}, {}, {} } };
    std::vector<std::vector<unsigned long long>> races;     // what each part of the memory held at the end of each race
    int                   phase = 0;
    std::vector<sRunning> running;
    unsigned long long    phaseStart = PlatformTicks();
    bool                  written = false;

    ~cTimes() { Write(); }
    void Write();
    void WritePart(FILE *file, const sTimedPhase &from, int parent, int depth) const;
    void EndPicture();
    void EndRace();
    void WriteLongPart(FILE *file, const sTimedPhase &from, const sLongPicture &picture, int parent, int depth) const;
};

static cTimes &Times()
{
    static cTimes times;
    return times;
}

bool gTimesActive = false;

void Times_Start(const char *name)
{
    cTimes &times = Times();
    std::vector<sTimedPart> &parts = times.phases[times.phase].parts;
    const int parent = times.running.empty() ? -1 : times.running.back().part;
    int part = 0;
    while (part < (int)parts.size() && (parts[(size_t)part].parent != parent || strcmp(parts[(size_t)part].name, name) != 0))
        part++;
    if (part == (int)parts.size())
        parts.push_back({ name, parent, 0, 0, 0, 0 });
    times.running.push_back({ part, PlatformTicks() });
}

void Times_Stop()
{
    const unsigned long long now = PlatformTicks();
    cTimes &times = Times();
    const sRunning &last = times.running.back();
    sTimedPart &part = times.phases[times.phase].parts[(size_t)last.part];
    const unsigned long long time = now - last.start;
    part.count++;
    part.sum += time;
    part.inPicture += time;
    if (time > part.longest)
        part.longest = time;
    times.running.pop_back();
}

void Times_Card(const char *name, double milliseconds)
{
    if (!gTimesActive)
        return;
    std::vector<sCardPart> &card = Times().phases[Times().phase].card;
    size_t part = 0;
    while (part < card.size() && strcmp(card[part].name, name) != 0)
        part++;
    if (part == card.size())
        card.push_back({ name, 0, 0.0, 0.0 });
    card[part].count++;
    card[part].sum += milliseconds;
    if (milliseconds > card[part].longest)
        card[part].longest = milliseconds;
}

// Keeps the last picture if it is one of the longest.
void cTimes::EndPicture()
{
    const size_t most = 12;
    sTimedPhase &now = phases[phase];
    sLongPicture picture = { now.pictures, 0, {} };
    for (sTimedPart &part : now.parts) {
        if (part.parent == -1)
            picture.time += part.inPicture;
        picture.parts.push_back(part.inPicture);
        part.inPicture = 0;
    }
    size_t place = now.longest.size();
    while (place > 0 && now.longest[place - 1].time < picture.time)
        place--;
    if (place == most)
        return;
    now.longest.insert(now.longest.begin() + (std::ptrdiff_t)place, picture);
    if (now.longest.size() > most)
        now.longest.pop_back();
}

// "/evenness FILE", kept in memory until the race is over
struct sEvenPicture {
    unsigned int step;
    float        milliseconds, making;      // since the one before; of them for what was made
    int          made;
};
static struct sEvenness {
    char                      name[260];
    int                       isRead, inRace, made;
    float                     making;
    unsigned long long        last;
    std::vector<sEvenPicture> pictures;
} sEven;

static float MillisecondsSince(unsigned long long start)
{
    return (float)((double)(PlatformTicks() - start) * 1000.0 / (double)PlatformTicksPerSecond());
}

void Times_Made(const char *what, unsigned long long start)
{
    if (sEven.name[0] == 0)
        return;
    const float time = MillisecondsSince(start);
    sEven.made++;
    sEven.making += time;
    if (sEven.inRace)
        fprintf(stderr, "/evenness: %s made in step %u: %.2f ms\n", what, gStepNumber, (double)time);
}

static void WriteEvenness()
{
    FILE *const file = sEven.pictures.empty() ? 0 : fopen(sEven.name, "a");
    if (file == 0)
        return;
    fprintf(file, "race, step, milliseconds, made, milliseconds for that\n");
    for (const sEvenPicture &picture : sEven.pictures)
        fprintf(file, "%u %.3f %d %.3f\n", picture.step, (double)picture.milliseconds, picture.made, (double)picture.making);
    fclose(file);
    sEven.pictures.clear();
}

static void CountEvenness()
{
    if (!sEven.isRead) {
        sEven.isRead = 1;
        if (!CmdLine_HasArg("/evenness") || !CmdLine_GetArgValue("/evenness", sEven.name, sizeof(sEven.name)))
            sEven.name[0] = 0;
    }
    if (sEven.name[0] == 0)
        return;
    const int inRace = cRandomWrapper::GetRandomWrapper()->m_randomEnabled ? 1 : 0;
    if (inRace && sEven.inRace)
        sEven.pictures.push_back({ gStepNumber, MillisecondsSince(sEven.last), sEven.making, sEven.made });
    else if (!inRace)
        WriteEvenness();
    sEven.inRace = inRace;
    sEven.made = 0;
    sEven.making = 0.0f;
    sEven.last = PlatformTicks();
}

void Times_Picture()
{
    CountEvenness();
    static bool isRead = false;
    if (!isRead) {
        isRead = true;
        gTimesActive = FindFileName();
    }
    if (!gTimesActive)
        return;
    cTimes &times = Times();
    times.EndPicture();
    const int phase = cRandomWrapper::GetRandomWrapper()->m_randomEnabled ? 1 : 0;      // on only while a track runs
    if (phase != times.phase) {
        if (times.phase == 1)
            times.EndRace();
        const unsigned long long now = PlatformTicks();
        times.phases[times.phase].time += now - times.phaseStart;
        times.phaseStart = now;
        times.phase = phase;
    }
    times.phases[phase].pictures++;
}

void Times_Step(unsigned int step)
{
    if (!gTimesActive)
        return;
    cTimes &times = Times();
    times.phases[times.phase].steps++;
    static const int last = CmdLine_HasArg("/steps") && !CmdLine_HasArg("/statehash") ? CmdLine_GetArgInt("/steps") : 0;
    if (last && times.phase == 1 && (int)step >= last) {
        times.Write();
        _Exit(0);
    }
}

void Times_Memory(const char *name, unsigned long long used, unsigned long long taken)
{
    if (!gTimesActive)
        return;
    std::vector<sMemoryPart> &memory = Times().phases[Times().phase].memory;
    size_t part = 0;
    while (part < memory.size() && strcmp(memory[part].name, name) != 0)
        part++;
    if (part == memory.size())
        memory.push_back({ name, 0, 0, 0, 0 });
    memory[part].used = used;
    memory[part].taken = taken;
    if (used > memory[part].mostUsed)
        memory[part].mostUsed = used;
    if (taken > memory[part].mostTaken)
        memory[part].mostTaken = taken;
}

void cTimes::EndRace()
{
    if (phases[1].memory.empty())
        return;
    std::vector<unsigned long long> used;
    for (const sMemoryPart &part : phases[1].memory)
        used.push_back(part.used);
    races.push_back(used);
}

static double Megabytes(unsigned long long bytes)
{
    return (double)bytes / 1048576.0;
}

static void (*sAtEnd)(void *);
static void *sAtEndData;

void Times_AtEnd(void (*function)(void *), void *data)
{
    sAtEnd = function;
    sAtEndData = data;
}

void Times_Write()
{
    if (sAtEnd)
        sAtEnd(sAtEndData);
    WriteEvenness();
    if (gTimesActive)
        Times().Write();
}

static double Milliseconds(unsigned long long ticks) { return (double)ticks * 1000.0 / (double)PlatformTicksPerSecond(); }

void cTimes::WritePart(FILE *file, const sTimedPhase &from, int parent, int depth) const
{
    for (size_t i = 0; i < from.parts.size(); i++) {
        const sTimedPart &part = from.parts[i];
        if (part.parent != parent || part.count == 0)
            continue;
        fprintf(file, "%10.1f %8llu %10.3f %10.3f  %*s%s\n", Milliseconds(part.sum), part.count, Milliseconds(part.sum) / (double)part.count,
                Milliseconds(part.longest), depth * 2, "", part.name);
        WritePart(file, from, (int)i, depth + 1);
    }
}

void cTimes::WriteLongPart(FILE *file, const sTimedPhase &from, const sLongPicture &picture, int parent, int depth) const
{
    for (size_t i = 0; i < picture.parts.size(); i++) {
        if (from.parts[i].parent != parent || Milliseconds(picture.parts[i]) < 0.1)
            continue;
        fprintf(file, "%10.1f  %*s%s\n", Milliseconds(picture.parts[i]), depth * 2, "", from.parts[i].name);
        WriteLongPart(file, from, picture, (int)i, depth + 1);
    }
}

void cTimes::Write()
{
    if (written)
        return;
    written = true;
    phases[phase].time += PlatformTicks() - phaseStart;
    FILE *file = fopen(sFileName, "w");
    if (file == 0) {
        fprintf(stderr, "/times: cannot be written: %s\n", sFileName);
        return;
    }
    for (const sTimedPhase &from : phases) {
        fprintf(file, "%s: %.0f ms, %u steps, %u pictures\n", from.name, Milliseconds(from.time), from.steps, from.pictures);
        fprintf(file, "%10s %8s %10s %10s  (milliseconds)\n", "all", "times", "each", "longest");
        WritePart(file, from, -1, 0);
        if (!from.card.empty())
            fprintf(file, "On the graphics card:\n");
        for (const sCardPart &part : from.card)
            fprintf(file, "%10.1f %8u %10.3f %10.3f  %s\n", part.sum, part.count, part.sum / (double)part.count, part.longest, part.name);
        if (!from.memory.empty())
            fprintf(file, "Memory on the graphics card:\n%10s %10s %10s %10s  (megabytes)\n", "used", "most", "taken", "most");
        for (const sMemoryPart &part : from.memory)
            fprintf(file, "%10.1f %10.1f %10.1f %10.1f  %s\n", Megabytes(part.used), Megabytes(part.mostUsed), Megabytes(part.taken), Megabytes(part.mostTaken), part.name);
        fprintf(file, "\n");
    }
    if (!races.empty()) {
        fprintf(file, "Memory used at the end of each race (megabytes):");
        for (const sMemoryPart &part : phases[1].memory)
            fprintf(file, " %s%s", part.name, &part == &phases[1].memory.back() ? "\n" : ",");
        for (const std::vector<unsigned long long> &race : races) {
            for (const unsigned long long used : race)
                fprintf(file, "%10.2f", Megabytes(used));
            fprintf(file, "\n");
        }
        fprintf(file, "\n");
    }
    for (const sLongPicture &picture : phases[1].longest) {
        fprintf(file, "Picture %u of the races\n", picture.number);
        WriteLongPart(file, phases[1], picture, -1, 0);
    }
    fclose(file);
}
