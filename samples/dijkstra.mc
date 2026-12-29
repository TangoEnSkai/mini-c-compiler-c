/* Finds shortest paths with Dijkstra's algorithm. Reads the number of places, which
 * can be up to 20, and the number of roads. Then reads the two places and the length
 * of each road. Writes how far every place is from place 0, or -1 if there is no way.
 */
const int size = 20;
const int infinite = 1000000000;
int road[400]; // the length of the road between two places, or 0
int distance[20], is_done[20];

/* Returns the nearest place that is not done, or -1 if none can be reached. */
int nearest(int places)
{
    int i, best;
    best = -1;
    while (i < places) {
        if (!is_done[i] && distance[i] < infinite && (best < 0 || distance[i] < distance[best])) best = i;
        ++i;
    }
    return best;
}

void main()
{
    int places, roads, i, place;
    places = read();
    roads = read();
    while (roads-- > 0) {
        int from, to;
        from = read();
        to = read();
        road[from * size + to] = road[to * size + from] = read();
    }
    while (++i < places) distance[i] = infinite;

    while ((place = nearest(places)) >= 0) {
        is_done[place] = 1;
        i = 0;
        while (i < places) {
            int length;
            length = road[place * size + i];
            if (length > 0 && distance[place] + length < distance[i]) distance[i] = distance[place] + length;
            ++i;
        }
    }

    i = 0;
    while (i < places) {
        if (distance[i] < infinite) write(distance[i]);
        else write(-1);
        ++i;
    }
}
