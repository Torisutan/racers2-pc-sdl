# The server for games over the internet in a container; compose.yaml starts it (docs/SERVER.md). It is meant for the folder of the unpacked package, which has the program.
FROM debian:12-slim
COPY --chmod=755 racers2-server /usr/local/bin/racers2-server
USER 65534:65534
ENTRYPOINT ["/usr/local/bin/racers2-server"]
CMD ["2310", "1000"]
