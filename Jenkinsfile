
pipeline {
    agent any

    options {
        timestamps()
        disableConcurrentBuilds()
    }

    environment {
        APP_NAME = 'network-monitor'
        APP_PORT = '18080'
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

                    echo "Starting Network Monitor on EC2 VM"

                    ./build/network-monitor "$APP_PORT" \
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
                            "http://127.0.0.1:${APP_PORT}/health" \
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
                        "http://127.0.0.1:${APP_PORT}/system"
                    echo

                    echo "Stats endpoint:"
                    curl -fsS \
                        "http://127.0.0.1:${APP_PORT}/stats"
                    echo

                    echo "Metrics endpoint:"
                    curl -fsS \
                        "http://127.0.0.1:${APP_PORT}/metrics" \
                        | grep -q network_monitor_cpu_usage_percent

                    echo "All API smoke tests passed"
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
