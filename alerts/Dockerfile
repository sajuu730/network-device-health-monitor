FROM python:3.12-slim
RUN pip install --no-cache-dir confluent-kafka==2.8.0
WORKDIR /app
COPY relay.py .
USER 65534:65534
CMD ["python","-u","relay.py"]
