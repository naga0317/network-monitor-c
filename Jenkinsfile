
pipeline {
    agent any

    options {
        timestamps()
        disableConcurrentBuilds()
    }

    environment {
        APP_NAME = 'network-monitor'
        APP_PORT = '18080'
        TEST_PORT = '18081'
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

                    echo "Starting temporary application for API testing"

                    ./build/network-monitor "$TEST_PORT" \
                        > /tmp/network-monitor-test.log 2>&1 &

                    APP_PID=$!

                    cleanup() {
                        kill "$APP_PID" 2>/dev/null || true
                        wait "$APP_PID" 2>/dev/null || true
                    }

                    trap cleanup EXIT

                    READY=0

                    for i in $(seq 1 20); do
                        if curl -fsS \
                            "http://127.0.0.1:${TEST_PORT}/health" \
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
                    curl -fsS \
                        "http://127.0.0.1:${TEST_PORT}/system"
                    echo

                    echo "Stats endpoint:"
                    curl -fsS \
                        "http://127.0.0.1:${TEST_PORT}/stats"
                    echo

                    echo "Metrics endpoint:"

                    curl -fsS \
                        "http://127.0.0.1:${TEST_PORT}/metrics" \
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

                    # Stop previous application instance
                    if [ -f "$APP_PID_FILE" ]; then

                        OLD_PID=$(cat "$APP_PID_FILE")

                        if [ -n "$OLD_PID" ] && kill -0 "$OLD_PID" 2>/dev/null; then

                            echo "Stopping previous application PID: $OLD_PID"

                            kill "$OLD_PID"

                            for i in $(seq 1 10); do
                                kill -0 "$OLD_PID" 2>/dev/null || break
                                sleep 1
                            done

                            if kill -0 "$OLD_PID" 2>/dev/null; then
                                echo "Previous application did not stop"
                                exit 1
                            fi
                        fi

                        rm -f "$APP_PID_FILE"
                    fi

                    # Start application in background using nohup
                    nohup ./build/network-monitor "$APP_PORT" \
                        > "$APP_LOG" 2>&1 < /dev/null &

                    APP_PID=$!

                    echo "$APP_PID" > "$APP_PID_FILE"

                    echo "Application PID: $APP_PID"

                    # Verify application process and health endpoint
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
                    echo "Network Monitor started successfully"

                    echo "Application: $APP_NAME"
                    echo "PID: $APP_PID"
                    echo "Port: $APP_PORT"
                    echo "Log file: $APP_LOG"

                    echo "Application deployment verification passed"
                '''
            }
        }
    }

    post {
        success {
            echo 'NETWORK MONITOR CI PIPELINE SUCCESS'
            echo 'Application is running in the background'
        }

        failure {
            echo 'NETWORK MONITOR CI PIPELINE FAILED'
        }

        always {
            echo 'Pipeline execution completed'
        }
    }
}
