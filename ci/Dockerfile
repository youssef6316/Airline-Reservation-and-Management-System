# Build/test image shared by Jenkins and the AFRP sandbox (Analyzer/Fixer/regression runs), so a fix verified in
# the sandbox is verified on exactly the toolchain CI uses. Bump the tag deliberately and in one place.
FROM gcc:13-bookworm

# git: data-isolation check and commit metadata; python3: AFRP failure hook; coreutils (timeout) ships in the base.
RUN apt-get update \
 && apt-get install -y --no-install-recommends git python3 ca-certificates \
 && rm -rf /var/lib/apt/lists/*

ENV TZ=UTC LC_ALL=C.UTF-8
WORKDIR /workspace
