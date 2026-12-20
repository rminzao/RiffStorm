file(GLOB workers "${ROOT}/tools/analysis/*.py" "${ROOT}/tools/analysis/*.cmd" "${ROOT}/tools/analysis/requirements.txt")
file(COPY ${workers} DESTINATION "${DEST}/IA")
