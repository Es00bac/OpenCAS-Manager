package com.opencas.manager.api

import retrofit2.http.Body
import retrofit2.http.POST

data class LocationRequest(
    val latitude: Double,
    val longitude: Double,
    val timestamp: Long
)

data class ApiResponse(
    val status: String,
    val message: String? = null
)

data class SomaticState(
    val primary_emotion: String?,
    val somatic_tag: String?
)

interface OpenCasApi {
    @POST("/api/identity/location")
    suspend fun reportLocation(@Body request: LocationRequest): ApiResponse

    @retrofit2.http.GET("/api/identity/somatic")
    suspend fun getSomaticState(): SomaticState
}
