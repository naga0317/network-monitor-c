FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc make libc6-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY Makefile .
COPY src ./src
RUN make

FROM ubuntu:24.04
RUN useradd --system --no-create-home --shell /usr/sbin/nologin monitor
WORKDIR /app
COPY --from=build /app/build/network-monitor /usr/local/bin/network-monitor
USER monitor
EXPOSE 8080
ENTRYPOINT ["/usr/local/bin/network-monitor", "8080"]
