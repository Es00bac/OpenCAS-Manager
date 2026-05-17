package com.opencas.manager.ui

import android.graphics.BitmapFactory
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.lifecycle.ViewModel
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.viewModelScope
import com.opencas.manager.api.OpenCasApi
import com.opencas.manager.model.Emotion
import com.opencas.manager.model.EmotionMapper
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import retrofit2.Retrofit
import retrofit2.converter.gson.GsonConverterFactory

class ExpressionViewModel(private val api: OpenCasApi?) : ViewModel() {
    private val _currentEmotion = MutableStateFlow(Emotion.NEUTRAL)
    val currentEmotion = _currentEmotion.asStateFlow()

    init {
        startPolling()
    }

    private fun startPolling() {
        viewModelScope.launch {
            while (true) {
                try {
                    val state = api?.getSomaticState()
                    _currentEmotion.value = EmotionMapper.fromSomatic(state?.primary_emotion ?: state?.somatic_tag)
                } catch (e: Exception) {
                    // Log error
                }
                delay(2000)
            }
        }
    }
}

@Composable
fun ExpressionScreen() {
    val context = LocalContext.current
    val prefs = remember { context.getSharedPreferences("opencas_prefs", android.content.Context.MODE_PRIVATE) }
    val serverUrl = prefs.getString("server_url", "http://10.0.2.2:8080") ?: "http://10.0.2.2:8080"
    
    val api = remember(serverUrl) {
        try {
            Retrofit.Builder()
                .baseUrl(serverUrl)
                .addConverterFactory(GsonConverterFactory.create())
                .build()
                .create(OpenCasApi::class.java)
        } catch (e: Exception) {
            null
        }
    }

    val viewModel = remember(api) { ExpressionViewModel(api) }
    val emotion by viewModel.currentEmotion.collectAsStateWithLifecycle()

    Box(modifier = Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
        Column(horizontalAlignment = Alignment.CenterHorizontally) {
            val assetPath = "emotions/${emotion.assetName}"
            val bitmap = remember(emotion) {
                try {
                    val inputStream = context.assets.open(assetPath)
                    BitmapFactory.decodeStream(inputStream).asImageBitmap()
                } catch (e: Exception) {
                    null
                }
            }

            bitmap?.let {
                Image(
                    bitmap = it,
                    contentDescription = emotion.name,
                    modifier = Modifier.size(300.dp)
                )
            } ?: Text("Loading expression...")

            Spacer(modifier = Modifier.height(16.dp))
            Text(emotion.name, style = MaterialTheme.typography.headlineSmall)
        }
    }
}
