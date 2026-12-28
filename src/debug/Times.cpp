// Times.cpp -- see Times.h. Not in the original.
//
// The file has one table for the races and one for all else, which is the start, the menus and the loading. Each line is a part of the
// line above it with less indentation; what no part accounts for is the difference. The longest pictures come last, each with its parts:
// they show what makes a race stutter.
#include "Times.h"
#include "CmdLine.h"
#include "PlatformTime.h"
#include "Random.h"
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
    sTimedPhase           phases[2] = { { "Start, menus and loading", {}, 0, 0, 0, {}, {} }, { "Races", {}, 0, 0, 0, {}, {} } };
    int                   phase = 0;
    std::vector<sRunning> running;
    unsigned long long    phaseStart = PlatformTicks();
    bool                  written = false;

    ~cTimes() { Write(); }
    void Write();
    void WritePart(FILE *file, const sTimedPhase &from, int parent, int depth) const;
    void EndPicture();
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

void Times_Picture()
{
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

void Times_Write()
{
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
        fprintf(file, "\n");
    }
    for (const sLongPicture &picture : phases[1].longest) {
        fprintf(file, "Picture %u of the races\n", picture.number);
        WriteLongPart(file, phases[1], picture, -1, 0);
    }
    fclose(file);
}
