# NAM v0.5.4 materializes Eigen vectors while processing each LSTM sample.
# Copy its sources into the build directory and use non-owning Eigen views.
function(cyfrin_prepare_nam source_dir output)
    set(destination "${CMAKE_CURRENT_BINARY_DIR}/nam-realtime")
    file(COPY "${source_dir}/NAM" DESTINATION "${destination}" PATTERN "lstm.*" EXCLUDE)
    set(header "${destination}/NAM/lstm.h")
    set(source "${destination}/NAM/lstm.cpp")
    file(READ "${source_dir}/NAM/lstm.h" header_text)
    file(READ "${source_dir}/NAM/lstm.cpp" source_text)
    # Detect incompatible Eigen signatures before applying the substitutions.
    if(NOT header_text MATCHES "Eigen::VectorXf get_hidden_state" OR NOT source_text MATCHES "const Eigen::VectorXf& hidden_state")
        message(FATAL_ERROR "Cyfrin Tone's NAM real-time adaptation requires Neural Amp Modeler Core v0.5.4")
    endif()
    string(REPLACE "Eigen::VectorXf get_hidden_state() const { return this->_xh(Eigen::placeholders::lastN(this->_get_hidden_size())); };"
        "auto get_hidden_state() const { return this->_xh.tail(this->_get_hidden_size()); };" header_text "${header_text}")
    string(REPLACE "const Eigen::VectorXf& x" "const Eigen::Ref<const Eigen::VectorXf>& x" header_text "${header_text}")
    string(REPLACE "const Eigen::VectorXf& x" "const Eigen::Ref<const Eigen::VectorXf>& x" source_text "${source_text}")
    string(REPLACE "  this->_ifgo = this->_w * this->_xh + this->_b;"
        "  this->_ifgo.noalias() = this->_w * this->_xh;\n  this->_ifgo += this->_b;" source_text "${source_text}")
    string(REPLACE "const Eigen::VectorXf& hidden_state" "const auto hidden_state" source_text "${source_text}")
    file(CONFIGURE OUTPUT "${header}" CONTENT "${header_text}" @ONLY)
    file(CONFIGURE OUTPUT "${source}" CONTENT "${source_text}" @ONLY)
    set("${output}" "${destination}" PARENT_SCOPE)
endfunction()
