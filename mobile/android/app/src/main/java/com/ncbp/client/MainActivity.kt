package com.ncbp.client

import android.Manifest
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.viewmodel.compose.viewModel
import java.text.SimpleDateFormat
import java.util.*

val DarkBg = Color(0xFF0C111B)
val CardBg = Color(0xFF141B2D)
val CardBorder = Color(0xFF1E2A42)
val SurfaceDark = Color(0xFF0C111B)
val TextPrimary = Color(0xFFF1F5F9)
val TextSecondary = Color(0xFF94A3B8)
val TextMuted = Color(0xFF64748B)
val TextDim = Color(0xFF475569)
val AccentPurple = Color(0xFF8B5CF6)
val AccentPurpleLight = Color(0xFFA78BFA)
val AccentIndigo = Color(0xFF6366F1)
val AccentCyan = Color(0xFF22D3EE)
val AccentGreen = Color(0xFF34D399)
val AccentRed = Color(0xFFF87171)
val InputBorder = Color(0xFF1E2A42)
val InputBg = Color(0xFF0C111B)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        requestNotificationPermission()
        enableEdgeToEdge()
        setContent {
            MaterialTheme(
                colorScheme = darkColorScheme(
                    background = DarkBg,
                    surface = CardBg,
                    primary = AccentPurple,
                    onPrimary = Color.White,
                    onBackground = TextPrimary,
                    onSurface = TextPrimary,
                )
            ) {
                NcbpApp()
            }
        }
    }

    private fun requestNotificationPermission() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            if (ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS)
                != PackageManager.PERMISSION_GRANTED) {
                ActivityCompat.requestPermissions(
                    this, arrayOf(Manifest.permission.POST_NOTIFICATIONS), 1001
                )
            }
        }
    }
}

@Composable
fun NcbpApp(vm: NcbpViewModel = viewModel()) {
    val connected by vm.isConnected
    val currentMode by vm.mode

    Scaffold(
        topBar = {
            NcbpTopBar(connected)
        },
        containerColor = DarkBg
    ) { padding ->
        LazyColumn(
            modifier = Modifier
                .fillMaxSize()
                .padding(padding)
                .padding(horizontal = 20.dp),
            verticalArrangement = Arrangement.spacedBy(16.dp),
            contentPadding = PaddingValues(vertical = 16.dp)
        ) {
            item { ConnectionCard(vm, connected) }
            item { ModeCard(currentMode) { vm.setMode(it) } }
            item { PeersCard(vm) }
            item { SendCard(vm, connected, currentMode) }
            item { HistoryCard(vm) }
            item { LogCard(vm) }
            item { Spacer(Modifier.height(32.dp)) }
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun NcbpTopBar(connected: Boolean) {
    TopAppBar(
        title = {
            Text(
                "NCBP Client",
                fontWeight = FontWeight.Bold,
                fontSize = 18.sp,
                color = TextPrimary
            )
        },
        actions = {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.padding(end = 16.dp)
            ) {
                Box(
                    modifier = Modifier
                        .size(8.dp)
                        .clip(CircleShape)
                        .background(if (connected) AccentGreen else AccentRed)
                )
                Spacer(Modifier.width(8.dp))
                Text(
                    if (connected) "CONNECTED" else "DISCONNECTED",
                    color = if (connected) AccentGreen else AccentRed,
                    fontWeight = FontWeight.Bold,
                    fontSize = 12.sp,
                    letterSpacing = 0.5.sp
                )
            }
        },
        colors = TopAppBarDefaults.topAppBarColors(
            containerColor = CardBg
        )
    )
}

@Composable
fun SectionLabel(text: String) {
    Text(
        text,
        color = TextMuted,
        fontSize = 11.sp,
        fontWeight = FontWeight.Bold,
        letterSpacing = 1.2.sp,
        modifier = Modifier.padding(bottom = 8.dp)
    )
}

@Composable
fun NcbpCard(
    modifier: Modifier = Modifier,
    content: @Composable ColumnScope.() -> Unit
) {
    Surface(
        modifier = modifier
            .fillMaxWidth()
            .border(1.dp, CardBorder, RoundedCornerShape(16.dp)),
        shape = RoundedCornerShape(16.dp),
        color = CardBg
    ) {
        Column(
            modifier = Modifier.padding(20.dp),
            content = content
        )
    }
}

@Composable
fun NcbpTextField(
    value: String,
    onValueChange: (String) -> Unit,
    label: String,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    isPassword: Boolean = false
) {
    Column(modifier = modifier) {
        Text(
            label,
            color = TextMuted,
            fontSize = 12.sp,
            fontWeight = FontWeight.SemiBold,
            modifier = Modifier.padding(bottom = 6.dp)
        )
        OutlinedTextField(
            value = value,
            onValueChange = onValueChange,
            enabled = enabled,
            modifier = Modifier.fillMaxWidth(),
            shape = RoundedCornerShape(10.dp),
            visualTransformation = if (isPassword) PasswordVisualTransformation()
                                   else VisualTransformation.None,
            colors = OutlinedTextFieldDefaults.colors(
                focusedBorderColor = AccentPurple,
                unfocusedBorderColor = InputBorder,
                disabledBorderColor = InputBorder,
                focusedContainerColor = InputBg,
                unfocusedContainerColor = InputBg,
                disabledContainerColor = CardBg,
                cursorColor = AccentPurpleLight,
                focusedTextColor = TextPrimary,
                unfocusedTextColor = TextPrimary,
                disabledTextColor = TextDim
            ),
            singleLine = true,
            textStyle = LocalTextStyle.current.copy(fontSize = 14.sp)
        )
    }
}

@Composable
fun GradientButton(
    text: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    colors: List<Color> = listOf(AccentPurple, Color(0xFF7C3AED))
) {
    val bgColors = if (enabled) colors else listOf(CardBorder, CardBorder)

    Box(
        modifier = modifier
            .clip(RoundedCornerShape(10.dp))
            .background(Brush.verticalGradient(bgColors))
            .clickable(enabled = enabled, onClick = onClick)
            .padding(horizontal = 24.dp, vertical = 12.dp),
        contentAlignment = Alignment.Center
    ) {
        Text(
            text,
            color = if (enabled) Color.White else TextDim,
            fontWeight = FontWeight.Bold,
            fontSize = 13.sp
        )
    }
}

@Composable
fun ConnectionCard(vm: NcbpViewModel, connected: Boolean) {
    SectionLabel("CONNECTION")
    NcbpCard {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            NcbpTextField(
                value = vm.host.value,
                onValueChange = { vm.host.value = it },
                label = "Server",
                modifier = Modifier.weight(2f),
                enabled = !connected
            )
            NcbpTextField(
                value = vm.port.value,
                onValueChange = { vm.port.value = it },
                label = "Port",
                modifier = Modifier.weight(1f),
                enabled = !connected
            )
        }

        Spacer(Modifier.height(12.dp))

        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            NcbpTextField(
                value = vm.passphrase.value,
                onValueChange = { vm.passphrase.value = it },
                label = "Passphrase",
                modifier = Modifier.weight(1f),
                enabled = !connected,
                isPassword = true
            )
            NcbpTextField(
                value = vm.deviceName.value,
                onValueChange = { vm.deviceName.value = it },
                label = "Device name",
                modifier = Modifier.weight(1f),
                enabled = !connected
            )
        }

        Spacer(Modifier.height(12.dp))

        Row(
            Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Switch(
                checked = vm.useTls.value,
                onCheckedChange = { vm.useTls.value = it },
                enabled = !connected,
                colors = SwitchDefaults.colors(
                    checkedThumbColor = Color.White,
                    checkedTrackColor = AccentPurple,
                    uncheckedThumbColor = TextDim,
                    uncheckedTrackColor = CardBorder
                )
            )
            Spacer(Modifier.width(8.dp))
            Text("TLS 1.3 encryption", color = TextSecondary, fontSize = 13.sp)
        }

        Spacer(Modifier.height(16.dp))

        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            GradientButton(
                text = "Connect",
                onClick = { vm.connect() },
                enabled = !connected
            )
            GradientButton(
                text = "Disconnect",
                onClick = { vm.disconnect() },
                enabled = connected,
                colors = listOf(Color(0xFFEF4444), Color(0xFFDC2626))
            )
        }
    }
}

@Composable
fun ModeCard(currentMode: Int, onModeChange: (Int) -> Unit) {
    SectionLabel("MODE")
    NcbpCard {
        Row(
            Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            listOf(
                NcbpBridge.MODE_BOTH to "Both",
                NcbpBridge.MODE_SEND to "Send Only",
                NcbpBridge.MODE_RECV to "Receive Only"
            ).forEach { (mode, label) ->
                val selected = currentMode == mode
                Box(
                    modifier = Modifier
                        .weight(1f)
                        .clip(RoundedCornerShape(10.dp))
                        .background(
                            if (selected) AccentPurple else SurfaceDark
                        )
                        .border(
                            1.dp,
                            if (selected) AccentPurple else CardBorder,
                            RoundedCornerShape(10.dp)
                        )
                        .clickable { onModeChange(mode) }
                        .padding(vertical = 12.dp),
                    contentAlignment = Alignment.Center
                ) {
                    Text(
                        label,
                        color = if (selected) Color.White else TextSecondary,
                        fontWeight = if (selected) FontWeight.Bold else FontWeight.SemiBold,
                        fontSize = 12.sp
                    )
                }
            }
        }
    }
}

@Composable
fun PeersCard(vm: NcbpViewModel) {
    SectionLabel("PEERS")
    NcbpCard {
        if (vm.peers.isEmpty()) {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(vertical = 24.dp),
                contentAlignment = Alignment.Center
            ) {
                Text("No peers connected", color = TextDim, fontSize = 13.sp)
            }
        } else {
            Row(
                Modifier
                    .fillMaxWidth()
                    .padding(bottom = 8.dp)
            ) {
                Text("DEVICE", color = TextMuted, fontSize = 11.sp,
                    fontWeight = FontWeight.Bold, letterSpacing = 0.5.sp,
                    modifier = Modifier.weight(1f))
                Text("SEND", color = TextMuted, fontSize = 11.sp,
                    fontWeight = FontWeight.Bold, letterSpacing = 0.5.sp,
                    modifier = Modifier.width(60.dp))
                Text("RECV", color = TextMuted, fontSize = 11.sp,
                    fontWeight = FontWeight.Bold, letterSpacing = 0.5.sp,
                    modifier = Modifier.width(60.dp))
            }

            Divider(color = CardBorder, thickness = 1.dp)

            vm.peers.forEachIndexed { index, peer ->
                Row(
                    Modifier
                        .fillMaxWidth()
                        .padding(vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Row(
                        Modifier.weight(1f),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Box(
                            modifier = Modifier
                                .size(8.dp)
                                .clip(CircleShape)
                                .background(AccentGreen)
                        )
                        Spacer(Modifier.width(10.dp))
                        Text(peer.name, color = TextPrimary, fontSize = 14.sp,
                            fontWeight = FontWeight.Medium)
                    }
                    Checkbox(
                        checked = peer.sendTo,
                        onCheckedChange = { vm.toggleSendTo(index) },
                        modifier = Modifier.width(60.dp),
                        colors = CheckboxDefaults.colors(
                            checkedColor = AccentPurple,
                            uncheckedColor = TextDim,
                            checkmarkColor = Color.White
                        )
                    )
                    Checkbox(
                        checked = peer.recvFrom,
                        onCheckedChange = { vm.toggleRecvFrom(index) },
                        modifier = Modifier.width(60.dp),
                        colors = CheckboxDefaults.colors(
                            checkedColor = AccentCyan,
                            uncheckedColor = TextDim,
                            checkmarkColor = Color.White
                        )
                    )
                }
                if (index < vm.peers.size - 1)
                    Divider(color = CardBorder, thickness = 1.dp)
            }
        }
    }
}

@Composable
fun SendCard(vm: NcbpViewModel, connected: Boolean, currentMode: Int) {
    var text by remember { mutableStateOf("") }
    val canSend = connected && currentMode != NcbpBridge.MODE_RECV

    SectionLabel("SEND CLIPBOARD")
    NcbpCard {
        Row(
            Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            OutlinedTextField(
                value = text,
                onValueChange = { text = it },
                modifier = Modifier.weight(1f),
                shape = RoundedCornerShape(10.dp),
                placeholder = {
                    Text("Type text to send...", color = TextDim, fontSize = 14.sp)
                },
                enabled = canSend,
                singleLine = true,
                colors = OutlinedTextFieldDefaults.colors(
                    focusedBorderColor = AccentPurple,
                    unfocusedBorderColor = InputBorder,
                    disabledBorderColor = InputBorder,
                    focusedContainerColor = InputBg,
                    unfocusedContainerColor = InputBg,
                    disabledContainerColor = CardBg,
                    cursorColor = AccentPurpleLight,
                    focusedTextColor = TextPrimary,
                    unfocusedTextColor = TextPrimary,
                ),
                textStyle = LocalTextStyle.current.copy(fontSize = 14.sp)
            )
            GradientButton(
                text = "Send",
                onClick = {
                    vm.sendClip(text)
                    text = ""
                },
                enabled = canSend && text.isNotBlank()
            )
        }
    }
}

@Composable
fun HistoryCard(vm: NcbpViewModel) {
    val dateFormat = remember { SimpleDateFormat("HH:mm:ss", Locale.getDefault()) }

    SectionLabel("CLIPBOARD HISTORY")
    NcbpCard {
        if (vm.clipHistory.isEmpty()) {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(vertical = 24.dp),
                contentAlignment = Alignment.Center
            ) {
                Text("No clips received yet", color = TextDim, fontSize = 13.sp)
            }
        } else {
            Column(
                modifier = Modifier.heightIn(max = 200.dp),
                verticalArrangement = Arrangement.spacedBy(2.dp)
            ) {
                vm.clipHistory.take(50).forEach { entry ->
                    Row(
                        Modifier
                            .fillMaxWidth()
                            .background(SurfaceDark, RoundedCornerShape(8.dp))
                            .padding(12.dp),
                        verticalAlignment = Alignment.Top
                    ) {
                        Text(
                            dateFormat.format(Date(entry.timestamp)),
                            color = TextDim,
                            fontSize = 11.sp,
                            fontFamily = FontFamily.Monospace,
                            modifier = Modifier.padding(end = 8.dp)
                        )
                        Text(
                            entry.source,
                            color = AccentPurpleLight,
                            fontSize = 12.sp,
                            fontWeight = FontWeight.SemiBold,
                            modifier = Modifier.padding(end = 8.dp)
                        )
                        Text(
                            entry.text,
                            color = TextPrimary,
                            fontSize = 13.sp,
                            maxLines = 2,
                            overflow = TextOverflow.Ellipsis,
                            modifier = Modifier.weight(1f)
                        )
                    }
                }
            }
        }
    }
}

@Composable
fun LogCard(vm: NcbpViewModel) {
    SectionLabel("EVENT LOG")
    NcbpCard {
        if (vm.logs.isEmpty()) {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(vertical = 24.dp),
                contentAlignment = Alignment.Center
            ) {
                Text("No events yet", color = TextDim, fontSize = 13.sp)
            }
        } else {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .heightIn(max = 180.dp)
                    .background(SurfaceDark, RoundedCornerShape(8.dp))
                    .padding(12.dp),
                verticalArrangement = Arrangement.spacedBy(4.dp)
            ) {
                vm.logs.take(30).forEach { line ->
                    Text(
                        line,
                        color = AccentGreen,
                        fontSize = 12.sp,
                        fontFamily = FontFamily.Monospace,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                }
            }
        }
    }
}
