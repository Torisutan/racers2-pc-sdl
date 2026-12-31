// Trees of boxes for rays, see RayTree.h.
#include "RayTree.h"
#include <algorithm>

static const float FAR_AWAY = 1.0e30f;
static const sRayBox NO_BOX = { { FAR_AWAY, FAR_AWAY, FAR_AWAY }, { -FAR_AWAY, -FAR_AWAY, -FAR_AWAY } };       // no ray meets it

static void Widen(sRayBox &box, const float *place)
{
    for (int i = 0; i < 3; i++) {
        box.low[i] = std::min(box.low[i], place[i]);
        box.high[i] = std::max(box.high[i], place[i]);
    }
}

static void Widen(sRayBox &box, const sRayBox &other)
{
    Widen(box, other.low);
    Widen(box, other.high);
}

static float GetMiddle(const sRayBox &box, int axis) { return box.low[axis] * 0.5f + box.high[axis] * 0.5f; }

// Half of its surface: how likely a ray meets it
static float GetSurface(const sRayBox &box)
{
    const float x = box.high[0] - box.low[0], y = box.high[1] - box.low[1], z = box.high[2] - box.low[2];
    return x < 0.0f ? 0.0f : x * y + y * z + z * x;
}

static void SetChild(sRayNode &node, int side, const sRayBox &box, uint32_t child)
{
    for (int i = 0; i < 3; i++) {
        node.low[side][i] = box.low[i];
        node.high[side][i] = box.high[i];
    }
    node.child[side] = child;
}

static const float *GetPoint(const float *places, size_t step, uint32_t number) { return places + step * number; }

static sRayBox GetBox(const sRayTriangle &triangle)
{
    sRayBox box = NO_BOX;
    Widen(box, triangle.start);
    float corner[3];
    for (int i = 0; i < 3; i++)
        corner[i] = triangle.start[i] + triangle.second[i];
    Widen(box, corner);
    for (int i = 0; i < 3; i++)
        corner[i] = triangle.start[i] + triangle.third[i];
    Widen(box, corner);
    return box;
}

// How many of these go to the first child: where the surfaces of both, times how many are in each, are the least (Wald: "On fast Construction of SAH-based Bounding Volume Hierarchies", 2007).
// Puts them in that order.
size_t cRayTree::FindSplit(const cSystemVector<sRayBox> &boxes, size_t first, size_t count, size_t most, const sRayBox &middles, int depth)
{
    enum { BINS = 16 };
    float best = FAR_AWAY;
    int bestAxis = -1, bestBin = 0;
    uint32_t *const order = &m_order[first];
    size_t half = 1;                        // what splitting in the middle would still need
    int needed = 0;
    while (half * most < count) {
        half *= 2;
        needed++;
    }
    const auto GetBin = [&middles](const sRayBox &box, int axis) {
        return std::min((int)((GetMiddle(box, axis) - middles.low[axis]) / (middles.high[axis] - middles.low[axis]) * (float)BINS), (int)BINS - 1);
    };
    if (m_isEven && depth + needed + 1 < DEEPEST) {
        int longest = 0;
        for (int i = 1; i < 3; i++)
            if (middles.high[i] - middles.low[i] > middles.high[longest] - middles.low[longest])
                longest = i;
        const float middle = (middles.low[longest] + middles.high[longest]) * 0.5f;
        const size_t left = (size_t)(std::partition(order, order + count, [&](uint32_t i) { return GetMiddle(boxes[i], longest) < middle; }) - order);
        if (left > 0 && left < count)
            return left;
    }
    for (int axis = 0; axis < 3 && depth + needed + 1 < DEEPEST; axis++) {
        if (!(middles.high[axis] - middles.low[axis] > 1.0e-6f))
            continue;
        sRayBox bins[BINS];
        size_t counts[BINS] = {};
        std::fill(bins, bins + BINS, NO_BOX);
        for (size_t i = 0; i < count; i++) {
            const int bin = GetBin(boxes[order[i]], axis);
            Widen(bins[bin], boxes[order[i]]);
            counts[bin]++;
        }
        float after[BINS] = {};             // the price of all from this one on
        sRayBox box = NO_BOX;
        size_t sum = 0;
        for (int i = BINS - 1; i > 0; i--) {
            Widen(box, bins[i]);
            sum += counts[i];
            after[i] = GetSurface(box) * (float)sum;
        }
        box = NO_BOX;
        sum = 0;
        for (int i = 0; i < BINS - 1; i++) {
            Widen(box, bins[i]);
            sum += counts[i];
            const float price = GetSurface(box) * (float)sum + after[i + 1];
            if (sum > 0 && sum < count && price < best) {
                best = price;
                bestAxis = axis;
                bestBin = i;
            }
        }
    }
    if (bestAxis >= 0)
        return (size_t)(std::partition(order, order + count, [&](uint32_t i) { return GetBin(boxes[i], bestAxis) <= bestBin; }) - order);
    // All at one place, or it would get too deep
    int axis = 0;
    for (int i = 1; i < 3; i++)
        if (middles.high[i] - middles.low[i] > middles.high[axis] - middles.low[axis])
            axis = i;
    std::nth_element(order, order + count / 2, order + count, [&](uint32_t a, uint32_t b) {
        const float x = GetMiddle(boxes[a], axis), y = GetMiddle(boxes[b], axis);
        return x < y || (!(y < x) && a < b);
    });
    return count / 2;
}

void cRayTree::Split(const cSystemVector<sRayBox> &boxes, size_t most)
{
    m_nodes.clear();
    m_order.resize(boxes.size());
    m_all = NO_BOX;
    m_depth = 1;
    for (size_t i = 0; i < boxes.size(); i++) {
        m_order[i] = (uint32_t)i;
        Widen(m_all, boxes[i]);
    }
    sRayNode empty;
    SetChild(empty, 0, NO_BOX, RAY_LEAF);
    SetChild(empty, 1, NO_BOX, RAY_LEAF);
    m_nodes.push_back(empty);
    if (boxes.empty())
        return;
    if (boxes.size() <= most) {
        SetChild(m_nodes[0], 0, m_all, RAY_LEAF + (uint32_t)(boxes.size() - 1) * RAY_COUNT);
        return;
    }
    cSystemVector<sWork> todo;
    todo.push_back({ 0, 0, 0, boxes.size(), 1 });
    while (!todo.empty()) {
        const sWork work = todo.back();
        todo.pop_back();
        m_depth = std::max(m_depth, work.depth);
        sRayBox middles = NO_BOX;
        for (size_t i = work.first; i < work.first + work.count; i++) {
            const sRayBox &box = boxes[m_order[i]];
            const float middle[3] = { GetMiddle(box, 0), GetMiddle(box, 1), GetMiddle(box, 2) };
            Widen(middles, middle);
        }
        const size_t left = FindSplit(boxes, work.first, work.count, most, middles, work.depth);
        const size_t firsts[2] = { work.first, work.first + left }, counts[2] = { left, work.count - left };
        for (int side = 0; side < 2; side++) {
            sRayBox box = NO_BOX;
            for (size_t i = firsts[side]; i < firsts[side] + counts[side]; i++)
                Widen(box, boxes[m_order[i]]);
            if (counts[side] <= most) {
                SetChild(m_nodes[work.node], side, box, RAY_LEAF + (uint32_t)(counts[side] - 1) * RAY_COUNT + (uint32_t)firsts[side]);
                continue;
            }
            const uint32_t child = (uint32_t)m_nodes.size();
            m_nodes.push_back(empty);
            SetChild(m_nodes[work.node], side, box, child);
            todo.push_back({ child, 0, firsts[side], counts[side], work.depth + 1 });
        }
    }
}

void cRayTree::SetTriangle(size_t place, const float *places, size_t step, const uint32_t *corners)
{
    sRayTriangle &triangle = m_triangles[place];
    triangle.number = m_order[place];
    triangle.part = 0;
    const uint32_t *const own = corners + (size_t)triangle.number * 3;
    const float *const a = GetPoint(places, step, own[0]), *const b = GetPoint(places, step, own[1]), *const c = GetPoint(places, step, own[2]);
    for (int i = 0; i < 3; i++) {
        triangle.start[i] = a[i];
        triangle.second[i] = b[i] - a[i];
        triangle.third[i] = c[i] - a[i];
    }
}

void cRayTree::Build(const float *places, size_t step, const uint32_t *corners, size_t numTriangles, size_t together)
{
    cSystemVector<sRayBox> boxes((numTriangles + together - 1) / together, NO_BOX);
    for (size_t i = 0; i < numTriangles; i++)
        for (size_t k = 0; k < 3; k++)
            Widen(boxes[i / together], GetPoint(places, step, corners[i * 3 + k]));
    m_isEven = together > 1;
    Split(boxes, together > 1 ? 1 : MOST_IN_LEAF);
    m_isEven = false;
    if (together > 1 && numTriangles > 0) {         // from boxes to triangles. Only the last box may have less than the others
        const cSystemVector<uint32_t> order = m_order;
        cSystemVector<uint32_t> firsts;
        m_order.clear();
        for (const uint32_t box : order) {
            firsts.push_back((uint32_t)m_order.size());
            for (size_t i = box * together; i < std::min((box + 1) * together, numTriangles); i++)
                m_order.push_back((uint32_t)i);
        }
        firsts.push_back((uint32_t)numTriangles);
        for (sRayNode &node : m_nodes)
            for (uint32_t &child : node.child)
                if (child >= RAY_LEAF) {
                    const uint32_t box = child & RAY_FIRST;
                    child = RAY_LEAF + (firsts[box + 1] - firsts[box] - 1) * RAY_COUNT + firsts[box];
                }
    }
    m_triangles.resize(numTriangles);
    for (size_t i = 0; i < numTriangles; i++)
        SetTriangle(i, places, step, corners);
}

void cRayTree::BuildOverBoxes(const cSystemVector<sRayBox> &boxes, size_t most)
{
    m_triangles.clear();
    Split(boxes, most);
}

void cRayTree::Adapt(const float *places, size_t step, const uint32_t *corners)
{
    for (size_t i = 0; i < m_triangles.size(); i++)
        SetTriangle(i, places, step, corners);
    for (size_t i = m_nodes.size(); i-- > 0;) {
        sRayNode &node = m_nodes[i];
        m_all = NO_BOX;                     // the last one is the root
        for (int side = 0; side < 2; side++) {
            sRayBox box = NO_BOX;
            if (node.child[side] < RAY_LEAF) {
                const sRayNode &child = m_nodes[node.child[side]];
                for (int k = 0; k < 2; k++) {
                    Widen(box, child.low[k]);
                    Widen(box, child.high[k]);
                }
            } else if (node.low[side][0] <= node.high[side][0]) {
                const uint32_t first = node.child[side] & RAY_FIRST, count = (node.child[side] - RAY_LEAF) / RAY_COUNT + 1;
                for (uint32_t k = first; k < first + count; k++)
                    Widen(box, GetBox(m_triangles[k]));
            }
            SetChild(node, side, box, node.child[side]);
            Widen(m_all, box);
        }
    }
}
