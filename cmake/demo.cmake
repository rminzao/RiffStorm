# Never overwrite an edited chart when rebuilding.
if(NOT EXISTS "${DEST}/Musicas/Asfalto")
  file(COPY "${ROOT}/assets/Asfalto" DESTINATION "${DEST}/Musicas")
endif()
