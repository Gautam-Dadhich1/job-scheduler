FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ cmake make libpq-dev libgtest-dev
WORKDIR /app
COPY . .
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j && ctest --test-dir build

FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends libpq5
COPY --from=build /app/build/scheduler /usr/local/bin/scheduler
USER nobody
CMD ["scheduler", "worker"]
