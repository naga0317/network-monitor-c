
pipeline {
    agent any

    options {
        timestamps()
        disableConcurrentBuilds()
    }

    environment {
        APP_NAME = 'network-monitor'
        APP_PORT = '18080'
        APP_PID_FILE = '/tmp/network-monitor.pid'
        APP_LOG = '/tmp/network-monitor.log'
    }

    stages {

        stage('Checkout') {
            steps {
                echo 'Checking out Network Monitor source'
                checkout scm
            }
        }

        stage('Build C Application') {
            steps {
                echo 'Compiling C application'

                sh '''
                    set -eu
                    make clean
                    make
                    test -x build/network-monitor

                    echo "C application compiled successfully"
                '''
            }
        }

        stage('API Smoke Tests') {
            steps {
                sh '''
                    set -eu

                    ./build/network-monitor 18081 \
                        > /tmp/network-monitor-test.log 2>&1 &

                    APP_PID=$!

                    cleanup() {
                        kill "$APP_PID" 2>/dev/null || true
                        wait "$APP_PID" 2>/dev/null || true
                    }

                    trap cleanup EXIT

                    READY=0

                    for i in $(seq 1 20); do
                        if curl -fsS http://127.0.0.1:18081/health \
                            > /tmp/health.json; then
                            READY=1
                            break
                        fi
                        sleep 1
                    done

                    test "$READY" -eq 1

                    echo "Health endpoint:"
                    cat /tmp/health.json
                    echo

                    echo "System endpoint:"
                    curl -fsS http://127.0.0.1:18081/system
                    echo

                    echo "Stats endpoint:"
                    curl -fsS http://127.0.0.1:18081/stats
                    echo

                    echo "Metrics endpoint:"
                    curl -fsS http://127.0.0.1:18081/metrics \
                        | grep -q network_monitor_cpu_usage_percent

                    echo "All API smoke tests passed"
                '''
            }
        }

        stage('Run Application') {
            steps {
                sh '''
                    set -eu

                    echo "Starting Network Monitor application"

                    # Stop the previous application instance, if present.
                    if [ -f "$APP_PID_FILE" ]; then
                        OLD_PID=$(cat "$APP_PID_FILE")

                        if [ -n "$OLD_PID" ] && kill -0 "$OLD_PID" 2>/dev/null; then
                            kill "$OLD_PID" 2>/dev/null || true

                            for i in $(seq 1 10); do
                                kill -0 "$OLD_PID" 2>/dev/null || break
                                sleep 1
                            done

                            if kill -0 "$OLD_PID" 2>/dev/null; then
                                echo "Previous process did not stop"
                                exit 1
                            fi
                        fi

                        rm -f "$APP_PID_FILE"
                    fi

                    # Start application in background.
                    nohup ./build/network-monitor "$APP_PORT" \
                        > "$APP_LOG" 2>&1 < /dev/null &

                    APP_PID=$!
                    echo "$APP_PID" > "$APP_PID_FILE"

                    echo "Application PID: $APP_PID"

                    # Wait for application health endpoint.
                    READY=0

                    for i in $(seq 1 20); do
                        if ! kill -0 "$APP_PID" 2>/dev/null; then
                            echo "Application process exited unexpectedly"
                            cat "$APP_LOG"
                            exit 1
                        fi

                        if curl -fsS \
                            "http://127.0.0.1:${APP_PORT}/health"; then
                            READY=1
                            break
                        fi

                        sleep 1
                    done

                    if [ "$READY" -ne 1 ]; then
                        echo "Application failed to become healthy"
                        cat "$APP_LOG"
                        exit 1
                    fi

                    echo
                    echo "Network Monitor is running successfully"
                    echo "PID: $APP_PID"
                    echo "Port: $APP_PORT"
                    echo "Log: $APP_LOG"
                '''
            }
        }
    }

    post {
        success {
            echo 'NETWORK MONITOR CI PIPELINE SUCCESS'
        }

        failure {
            echo 'NETWORK MONITOR CI PIPELINE FAILED'
        }

        always {
            echo 'Pipeline execution completed'
        }
    }
}
