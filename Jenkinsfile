// =====================================================================================================
// Airline Reservation System - Linux CI pipeline (AFRP testbed)
//
// Runs inside ci/Dockerfile (gcc 13, Debian bookworm), the same image the AFRP sandbox uses, so CI and the
// agents build and test on one toolchain. Requires the Docker Pipeline plugin and Docker on the agent.
//
// Stages: Preflight -> Build -> Tier L0 -> Tier L1 -> Tier L2 -> Verify Test Data Isolation.
// Every tier runs even when an earlier one fails (catchError), so a failing run always ships the full
// picture (JUnit + logs + reports/summary_<tier>.json) to Jenkins and to the AFRP failure hook.
// =====================================================================================================
pipeline {
    agent {
        dockerfile {
            filename 'ci/Dockerfile'
            // The AFRP hook script lives on the Jenkins host; mount it read-only into the build container.
            args '-v /opt/afrp:/opt/afrp:ro'
        }
    }

    options {
        timeout(time: 20, unit: 'MINUTES')
        timestamps()
        disableConcurrentBuilds()
        buildDiscarder(logRotator(numToKeepStr: '30'))
    }

    parameters {
        booleanParam(
            name: 'RUN_CLEAN_BUILD',
            defaultValue: true,
            description: 'Run "make clean" before building (bin/ and build/ are removed)'
        )
        string(
            name: 'ARS_RANDOM_SEED',
            defaultValue: '20260101',
            description: 'Seed for IdGenerator; keep fixed so a failing build can be replayed exactly'
        )
        booleanParam(
            name: 'ENABLE_AFRP_HOOK',
            defaultValue: false,
            description: 'Send the failure package to the AFRP Orchestrator when the build fails'
        )
        string(
            name: 'AFRP_HOOK_CMD',
            defaultValue: 'python3 /opt/afrp/afrp_hook.py',
            description: 'Command that runs the AFRP failure hook (stdlib-only Python script)'
        )
    }

    environment {
        REPORTS_DIR     = 'reports'
        TZ              = 'UTC'
        LC_ALL          = 'C.UTF-8'
        ARS_RANDOM_SEED = "${params.ARS_RANDOM_SEED}"
        CLEAN_BUILD     = "${params.RUN_CLEAN_BUILD}"
        AFRP_HOOK_CMD   = "${params.AFRP_HOOK_CMD}"
    }

    stages {
        stage('Preflight & Environment') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    echo "=== AFRP CI Preflight & Environment Check ==="
                    uname -srm
                    g++ --version | head -n 1
                    make --version | head -n 1
                    python3 --version
                    echo "commit: $(git rev-parse HEAD)"
                    git status --short

                    python3 -m json.tool afrp.config.json > /dev/null
                    echo "afrp.config.json is valid JSON"

                    rm -rf "$REPORTS_DIR"
                    mkdir -p "$REPORTS_DIR/logs" "$REPORTS_DIR/dumps"
                    ./scripts/run_tests.sh --list | tee "$REPORTS_DIR/logs/suites.tsv"
                '''
            }
        }

        stage('Build Production Binary') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    if [ "$CLEAN_BUILD" = "true" ]; then make clean; fi
                    make -j"$(nproc)" all 2>&1 | tee "$REPORTS_DIR/logs/build.log"
                '''
            }
        }

        stage('Tier L0: Unit Tests') {
            steps {
                catchError(buildResult: 'FAILURE', stageResult: 'FAILURE') {
                    sh '''#!/usr/bin/env bash
                        set -euo pipefail
                        ./scripts/run_tests.sh --tier l0 --xml 2>&1 | tee "$REPORTS_DIR/logs/l0.log"
                    '''
                }
            }
        }

        stage('Tier L1: Integration Tests') {
            steps {
                catchError(buildResult: 'FAILURE', stageResult: 'FAILURE') {
                    sh '''#!/usr/bin/env bash
                        set -euo pipefail
                        ./scripts/run_tests.sh --tier l1 --xml 2>&1 | tee "$REPORTS_DIR/logs/l1.log"
                    '''
                }
            }
        }

        stage('Tier L2: System & UAT Tests') {
            steps {
                catchError(buildResult: 'FAILURE', stageResult: 'FAILURE') {
                    sh '''#!/usr/bin/env bash
                        set -euo pipefail
                        ./scripts/run_tests.sh --tier l2 --xml 2>&1 | tee "$REPORTS_DIR/logs/l2.log"
                    '''
                }
            }
        }

        stage('Verify Test Data Isolation') {
            steps {
                sh '''#!/usr/bin/env bash
                    set -euo pipefail
                    echo "=== Verify Test Data Isolation ==="
                    # Tests run against temporary copies (ARS_TEST_DATA_DIR), so NOTHING under data/ - including
                    # data/test_env - and no scratch file under tests/ may change.
                    violations="$(git status --porcelain --untracked-files=all -- data/ tests/)"
                    if [ -n "$violations" ]; then
                        echo "FATAL: the test run modified tracked or created untracked files:"
                        echo "$violations"
                        exit 1
                    fi
                    echo "Data isolation verified: 0 modifications under data/ and tests/"
                '''
            }
        }
    }

    post {
        always {
            junit allowEmptyResults: true, testResults: 'reports/*.xml'
            archiveArtifacts artifacts: 'reports/**/*, afrp.config.json', allowEmptyArchive: true
        }

        failure {
            script {
                echo '[AFRP CI STATUS] BUILD FAILURE DETECTED. Reports and logs are preserved under reports/.'
                if (params.ENABLE_AFRP_HOOK) {
                    // The hook uploads reports/ itself; it must never change the build result, hence "|| echo".
                    sh '''#!/usr/bin/env bash
                        set -uo pipefail
                        commit="$(git rev-parse HEAD)"
                        # Strip any credentials embedded in the remote URL before it leaves the agent.
                        repo_url="$(git config --get remote.origin.url | sed -E 's#^(https?://)[^@/]+@#\\1#')"
                        branch="${BRANCH_NAME:-${GIT_BRANCH:-}}"
                        branch="${branch#origin/}"
                        timeout 120 ${AFRP_HOOK_CMD} \
                            --job "$JOB_NAME" \
                            --build-number "$BUILD_NUMBER" \
                            --build-url "$BUILD_URL" \
                            --commit "$commit" \
                            --repo-url "$repo_url" \
                            --branch "$branch" \
                            --config afrp.config.json \
                            --reports-dir "$REPORTS_DIR" \
                            || echo "[AFRP HOOK] hook failed with exit $?; build result unchanged"
                    '''
                } else {
                    echo '[AFRP HOOK] Disabled (ENABLE_AFRP_HOOK=false). Skipping agent trigger.'
                }
            }
        }

        success {
            echo '[AFRP CI STATUS] BUILD SUCCESSFUL. All test tiers passed; test data isolation verified.'
        }
    }
}
