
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

        stage('Build Docker Image') {
            steps {
                sh '''
                    set -eu

                    docker build --tag "$APP_NAME:$BUILD_NUMBER" .
                '''
            }
        }

        stage('Run and Test in Docker') {
            steps {
                sh '''
                    set -eu

                    CONTAINER_NAME="${APP_NAME}-${BUILD_NUMBER}"

                    docker run --detach \
                        --name "$CONTAINER_NAME" \
                        --publish "127.0.0.1:${APP_PORT}:8080" \
                        "$APP_NAME:$BUILD_NUMBER"

                    READY=0

                    for i in $(seq 1 20); do

                        if [ "$(docker inspect --format='{{.State.Running}}' "$CONTAINER_NAME")" != "true" ]; then
                            echo "Application container exited unexpectedly"
                            docker logs "$CONTAINER_NAME"
                            exit 1
                        fi

                        if curl -fsS \
                            "http://127.0.0.1:${APP_PORT}/health" \
                            > /tmp/network-monitor-docker-health.json; then

                            READY=1
                            break
                        fi

                        sleep 1
                    done

                    if [ "$READY" -ne 1 ]; then
                        echo "Application container failed to become healthy"
                        docker logs "$CONTAINER_NAME"
                        exit 1
                    fi

                    echo "Health endpoint:"
                    cat /tmp/network-monitor-docker-health.json
                    echo

                    echo "System endpoint:"
                    curl -fsS "http://127.0.0.1:${APP_PORT}/system"
                    echo

                    echo "Stats endpoint:"
                    curl -fsS "http://127.0.0.1:${APP_PORT}/stats"
                    echo

                    echo "Metrics endpoint:"
                    curl -fsS "http://127.0.0.1:${APP_PORT}/metrics" \
                        | grep -q network_monitor_cpu_usage_percent

                    echo
                    echo "Docker container API smoke tests passed"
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
            sh '''
                docker rm --force "${APP_NAME}-${BUILD_NUMBER}" >/dev/null 2>&1 || true
            '''
            echo 'Pipeline execution completed'
        }
    }
}
