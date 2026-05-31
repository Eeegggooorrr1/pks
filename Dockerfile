FROM ubuntu:24.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        ca-certificates \
        catch2 \
        cmake \
        libsqlite3-dev \
        libssl-dev \
        ninja-build \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src

COPY CMakeLists.txt ./
COPY include ./include
COPY src ./src
COPY tests ./tests

RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build \
    && ctest --test-dir build --output-on-failure


FROM ubuntu:24.04 AS runtime

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        libsqlite3-0 \
        libssl3 \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --create-home --shell /bin/sh securechat

WORKDIR /app

COPY --from=builder /src/build/client_app /opt/securechat/bin/client_app
COPY --from=builder /src/build/server_app /opt/securechat/bin/server_app
COPY --from=builder /src/build/tests/chat_tests /opt/securechat/tests/chat_tests
COPY --from=builder /src/build/tests/scenarios /opt/securechat/tests/scenarios

RUN chmod +x \
        /opt/securechat/bin/client_app \
        /opt/securechat/bin/server_app \
        /opt/securechat/tests/chat_tests \
        /opt/securechat/tests/scenarios/* \
    && mkdir -p /app/chat_data /app/server_data \
    && chown -R securechat:securechat /app /opt/securechat

USER securechat

EXPOSE 5555
VOLUME ["/app/chat_data", "/app/server_data"]

CMD ["/opt/securechat/bin/server_app", "5555"]
