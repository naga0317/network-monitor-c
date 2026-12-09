
pipeline {
    agent any

    options {
        timestamps()
        disableConcurrentBuilds()
    }

    environment {
        APP_NAME = 'network-monitor'
        IMAGE_TAG = "network-monitor:${BUILD_NUMBER}"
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
                '''
            }
        }

        stage('API Smoke Tests') {
            steps {
                sh '''
                    set -eu

                    ./build/network-monitor 18080 \
                        > /tmp/network-monitor-test.log 2>&1 &

                    APP_PID=$!
                    trap 'kill "$APP_PID" 2>/dev/null || true' EXIT

                    READY=0

                    for i in $(seq 1 20); do
                        if curl -fsS http://127.0.0.1:18080/health \
                            > /tmp/health.json; then
                            READY=1
                            break
                        fi
                        sleep 1
                    done

                    test "$READY" -eq 1

                    cat /tmp/health.json

                    curl -fsS http://127.0.0.1:18080/system
                    echo

                    curl -fsS http://127.0.0.1:18080/stats
                    echo

                    curl -fsS http://127.0.0.1:18080/metrics \
                        | grep -q network_monitor_cpu_usage_percent

                    echo "All API smoke tests passed"
                '''
            }
        }

        stage('Build Docker Image') {
            steps {
                sh '''
                    set -eu
                    sudo docker build -t "$IMAGE_TAG" .
                    sudo docker images "$IMAGE_TAG"
                '''
            }
        }

        stage('Docker Container Test') {
            steps {
                sh '''
                    set -eu

                    CONTAINER_NAME="network-monitor-ci-${BUILD_NUMBER}"

                    cleanup() {
                        sudo docker rm -f "$CONTAINER_NAME" >/dev/null 2>&1 || true
                    }

                    cleanup
                    trap cleanup EXIT

                    sudo docker run -d \
                        --name "$CONTAINER_NAME" \
                        -p 127.0.0.1:18081:8080 \
                        "$IMAGE_TAG"

                    READY=0

                    for i in $(seq 1 20); do
                        if curl -fsS http://127.0.0.1:18081/health; then
                            READY=1
                            break
                        fi
                        sleep 1
                    done

                    test "$READY" -eq 1

                    echo "Docker container test passed"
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
