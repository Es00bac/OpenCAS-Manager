package com.opencas.manager.service

import android.content.Intent
import android.speech.RecognitionService
import android.util.Log

class AssistantRecognitionService : RecognitionService() {
    override fun onStartListening(recognizerIntent: Intent?, listener: Callback?) {
        Log.d("AssistantRecognition", "Start listening")
    }

    override fun onCancel(listener: Callback?) {
        Log.d("AssistantRecognition", "Cancel listening")
    }

    override fun onStopListening(listener: Callback?) {
        Log.d("AssistantRecognition", "Stop listening")
    }
}
