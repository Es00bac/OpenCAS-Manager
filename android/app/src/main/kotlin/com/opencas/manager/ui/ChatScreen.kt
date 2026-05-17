package com.opencas.manager.ui

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Send
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.lifecycle.ViewModel
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.viewModelScope
import com.opencas.manager.api.OpenCasApi
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import retrofit2.Retrofit
import retrofit2.converter.gson.GsonConverterFactory

data class Message(val text: String, val isUser: Boolean)

class ChatViewModel(private val api: OpenCasApi?) : ViewModel() {
    private val _messages = MutableStateFlow<List<Message>>(emptyList())
    val messages = _messages.asStateFlow()

    fun sendMessage(text: String) {
        if (text.isBlank()) return
        
        _messages.value += Message(text, true)
        
        viewModelScope.launch {
            try {
                // Mock response for now, in reality you'd call api.sendMessage
                // val response = api?.sendMessage(ChatRequest(text))
                _messages.value += Message("I heard you: $text. (API Integration WIP)", false)
            } catch (e: Exception) {
                _messages.value += Message("Error: ${e.message}", false)
            }
        }
    }
}

@Composable
fun ChatScreen() {
    val context = androidx.compose.ui.platform.LocalContext.current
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

    val viewModel = remember(api) { ChatViewModel(api) }
    val messages by viewModel.messages.collectAsStateWithLifecycle()
    var inputText by remember { mutableStateOf("") }

    Column(modifier = Modifier.fillMaxSize().padding(8.dp)) {
        LazyColumn(modifier = Modifier.weight(1f).fillMaxWidth()) {
            items(messages) { message ->
                Card(
                    modifier = Modifier
                        .padding(vertical = 4.dp)
                        .fillMaxWidth(0.8f)
                        .align(if (message.isUser) androidx.compose.ui.Alignment.End else androidx.compose.ui.Alignment.Start),
                    colors = CardDefaults.cardColors(
                        containerColor = if (message.isUser) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.secondaryContainer
                    )
                ) {
                    Text(text = message.text, modifier = Modifier.padding(8.dp))
                }
            }
        }

        Row(modifier = Modifier.fillMaxWidth().padding(top = 8.dp)) {
            OutlinedTextField(
                value = inputText,
                onValueChange = { inputText = it },
                modifier = Modifier.weight(1f),
                placeholder = { Text("Ask anything...") }
            )
            IconButton(
                onClick = {
                    viewModel.sendMessage(inputText)
                    inputText = ""
                },
                modifier = Modifier.padding(start = 8.dp)
            ) {
                Icon(Icons.Filled.Send, contentDescription = "Send")
            }
        }
    }
}
